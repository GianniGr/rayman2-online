#include "AI/ConvCst.h"
#include "AI/ConvAct.h"
#include "AI/ConvFild.h"

#include <stddef.h>
#include <string.h>
#include "GAM/GameEng.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM.h"
#include "GAM/ZdxStuff.h"
#include "MEC.h"
#include "GAM/PlayAnim.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Actions/MSSound.h"
#include "MTH/MTH3D.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "AI.h"
#include "AI/Specif/PC_Function.h"
#include "AI/Function.h"
#include "AI/ProtFunc.h"
#include "IPT/IPT_Main.h"
#include "SCT/SectExt.h"
#include "IPT/IPT_Hdl.h"
#include "AI/EnumType.h"
#include "FON/fontext.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Init_Gli.h"
#include "AI/DataRay2.h"
#include "MTH/MTH_flt.h"
#include "MEC/DNMSurSt.h"
#include "GAM/Actions/StdGame.h"

extern unsigned long g_xMask;   /* 0x004B9C44 */

MTH3D_tdstVector     g_stCollideParameterPoint;   /* 0x004E93D0 */
MTH3D_tdstVector     g_stCollideParameterVector;  /* 0x004E93B0 */
MTH3D_tdstVector     g_stCollideResultPoint;      /* 0x004E9400 */
MTH3D_tdstVector     g_stCollideResultVector;     /* 0x004E93A0 */
HIE_tdxHandleToSuperObject g_hSuperObjectHit;     /* 0x004E93F8 */
unsigned long g_ulMode=0xFFFFFFFF;                 /* 0x004A40E4 */

unsigned long g_ulOverRideRayTraceSpoMask = HIE_C_Flag_ulNotHitByRayTrace;   /* 0x004A40E8 */

char                 AI_PC_szSlotScoreBuf[16];        /* 0x004E93C0 */
char                 AI_PC_szSlotDateBuf[16];         /* 0x004E93E0 */
char                 AI_PC_szSlotNameBuf[8];          /* 0x004E93F0 */

#include "GAM/TextFrmt.h"

#include "GAM/HitPts.h"
#include "GAM/Caps.h"
#include <stdio.h>
#include "POS.h"
#include "GLI/Camera.h"
#include "GAM/Actions/MSWay.h"
#include "GEO.h"

#include "SPO/HieDef.h"

/* 0x00478380 */
HIE_tdxHandleToSuperObject fn_hGetNearestActorInSectorWithAnyCustombit(
    HIE_tdxHandleToSuperObject _hMe,
    HIE_tdxHandleToSuperObject _hSector,
    unsigned long _ulFilterCustomBits);

/* 0x00487830 */
static __inline unsigned long HIE_fn_ulGetSuperObjectType(struct HIE_tdstSuperObject_ *_hSprObj);

#define AI_FR2_xNormOne     (1.0f)
#define AI_FR2_xNormEpsilon (1.0e-9f)

#include "AI/GSParam.h"
#include "TMR/Specif/counter.h"
#include "AI/StrIntel.h"

struct WP_tdstGraph_;
struct WP_tdstWayPoint_;

#include "AI/WPgraphe.h"

#include "acp_opfi.h"
#include "AI/AITools.h"

/* 0x4B9C0C */
unsigned long g_ulCollideTimeCounter=0;

#include "RND/RND.h"

#include "AI/AI_Proto.h"
#include "SPO/HieExt.h"

void __cdecl fn_vReinitActors(HIE_tdxHandleToSuperObject hSuperObj);

#include "SCT/Sector.h"

#include "COL/Inters.h"

#include "GAM/ia_dnm.h"

#define C_ucPlanxOy 0
#define C_ucPlanyOz 1
#define C_ucPlanzOx 2

#include "GEO/GeoObj.h"
#include "GEO/Element.h"

#define AI_VPAX_xEpsilon  (1.0e-4f)

#include "GAM/Actions/3dData.h"

#include "GAM/STRUCTUR/Engmode.h"

#include "SND/SND.h"
#include "GAM/Micros.h"
#include "GAM/Basic.h"

#define AI_C_WOT_ulNoObstacle  0x00000000UL
#define AI_C_WOT_ulGround      0x00000001UL
#define AI_C_WOT_ulWall        0x00000004UL
#define AI_C_WOT_ulCeiling     0x00000010UL
#define AI_C_WOT_ulWater       0x00000040UL
#define AI_C_WOT_ulMobile      0x00010000UL

#define AI_M_AddObstacleNorm(_acc, _p_stObstacle)                                        \
    do {                                                                                 \
        const MTH3D_tdstVector *_p_stN = DNM_M_p_stObstacleGetNorm(_p_stObstacle);       \
        (_acc).xX += _p_stN->xX;                                                         \
        (_acc).xY += _p_stN->xY;                                                         \
        (_acc).xZ += _p_stN->xZ;                                                         \
    } while (0)

/* 0x00479220 */
extern GMT_tdxMask __cdecl fn_xMaskOfObstacle(DNM_tdstObstacle *_p_stObstacle);

#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"

#define AI_C_xDegToRad_f1   0.017453292f

#define AI_DNM_OBS_xRate            0x00
#define AI_DNM_OBS_stContact        0x10
#define AI_DNM_OBS_hCollidedMat     0x20

#include "AI/DsgMem.h"
#define AI_GBA_C_VALID_GET  1

#include "IPT/IPT.h"

#include "GAM/Specif/PC_SaveSlot.h"

/* 0x004194B0 */
long WPG_fn_lNumberOfWaypointOfGraph (WP_tdHandleOfGraph hGraph) {
	return (LST2_M_DynamicGetNumberOfElements(&hGraph->m_hListOfNode)) ;
}

#define _WP_D_WAYPOINT_FRIEND_
#include "AI/WPWayPt.h"

#include "GAM/Actions/SectInfo.h"

#include "POS/PosProto.h"
#include "PO/POProto.h"
#include "PCS/PCS_Prt.h"

#define AI_FR2_dColinearEps  (0.002)          /* 0x49ccd0 */
#define AI_FR2_xInfinitMinus (-1.70141102e38f) /* 0x49ccc0 */

#define AI_FR2_vCross(r, a, b) do {                  \
    float _cx = (a)[1] * (b)[2] - (a)[2] * (b)[1];   \
    float _cy = (a)[2] * (b)[0] - (a)[0] * (b)[2];   \
    float _cz = (a)[0] * (b)[1] - (a)[1] * (b)[0];   \
    (r)[0] = _cx; (r)[1] = _cy; (r)[2] = _cz;        \
} while (0)

/* 0x4E9500 */
extern char		TEXT_gc_ViewportFixed;

#include "GLD/GLD_Pub.h"

#define AI_TA_xInv640  (0.0015625f)     /* 0x49cca4 */
#define AI_TA_xInv480  (0.0020833334f)  /* 0x49cca8 */
#define AI_TA_xHalf    (0.5f)           /* 0x49cc9c */

#include "GAM/Always.h"
#include "GAM/Macros.h"
#include "MEC/MecBase.h"

void fn_vInternGetZDxCenter( HIE_tdxHandleToSuperObject _hCharacter, GMT_tdxMask _xMask, unsigned char _ucZoneType, ACP_tdxBool _bInGlobalCoordinates, MTH3D_tdstVector *_p_stReturnVector );

ACP_tdxBool __cdecl fn_vGetZoneCenter(ACP_tdxHandleOfObject _hGeoObj, MTH3D_tdstVector *_hZoneCenter);

#define AI_FUNC_ulInfinitPlus   (0x7F7FFFF8u)

#include "AI/List.h"

long __cdecl fn_lAddColor(long color1, long color2);

/* 0x47D190 */
tdstNodeInterpret *__cdecl fn_p_stEvalRedOrGreenOrBlueOrAlpha( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *lValue);

tdstNodeInterpret *__cdecl fn_p_stEvalRGB( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

tdstNodeInterpret *__cdecl fn_p_stEvalAlpha( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

#include "GMT/GmtFunct.h"
#include "GLI/Material.h"
#include "MTH/MTH2D.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"

#include "GAM/GamSave.h"

#include "GAM/GamOpt.h"

#include "SAI/SAI_Enum.h"
#include "SAI/SAI_Pub.h"

#define AI_GMT_C_ulInvalidHandle        ((unsigned long)0xCDCDCDCD)
#define AI_GMT_C_InvalidCollideMaterial ((unsigned long)0xFFFFFFFF)

#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"

/* Copy protection removed. The AI functions of the original PC protection block
   (PRO_ExecuteVariable, ACT_ComputeProtectKey, MATH_Xor/.../MemoryValue, ACT_UpdateChecksum; the
   console versions of the engine have none of them) mark their calling actor as a protection
   actor: it stops thinking (fn_vMakeCharacterReact), so its checks never run. */
void __cdecl AI_fn_vSetProtectionActor(HIE_tdstSuperObject *p_SuperObjPerso)
{
    MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(p_SuperObjPerso, StandardGame);

    if (hStdGame != NULL)
    {
        fn_vStandardGameSetCustomBits(hStdGame,
            fn_ulStandardGameGetCustomBits(hStdGame) | GAM_C_CustBitProtection);
    }
}

tdstNodeInterpret *__cdecl fn_p_stEvalRGBA( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

tdstNodeInterpret *__cdecl fn_p_stEvalRed( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);
tdstNodeInterpret *__cdecl fn_p_stEvalGreen( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);
tdstNodeInterpret *__cdecl fn_p_stEvalBlue( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

extern unsigned long g_ulSpoMask;

/* 0x0047AC90 */
void fn_vComputeCollideResult (HIE_tdxHandleToSuperObject hSender)
{
	HIE_tdxHandleToSuperObject						hSuperObjectHit,hSaveSO;
	HIE_tdxHandleToSuperObject						hCurrentPerso;
	SECT_tdxHandleOfElementLstCharacter				hCharacterList;
	MTH3D_tdstVector								stCollidepoint;
	MTH3D_tdstVector								stCollideVector;
	HIE_tdxHandleToSuperObject						hSector1,hSector ;
	SECT_tdxHandleOfElementLstGraphicInteraction	hList;
	SECT_tdxHandleOfElementLstActivityInteraction	hInterList;
	long											i,j;
	BOOL											bDynamCollide = FALSE;

	MTH3D_M_vNullVector (&stCollideVector);
	MTH3D_M_vNullVector (&g_stCollideResultPoint);
	MTH3D_M_vNullVector (&g_stCollideResultVector);
	g_hSuperObjectHit = NULL;
	hSaveSO = NULL;
	hSuperObjectHit = NULL;

	hSector1 = SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&g_stCollideParameterPoint);
	MTH3D_M_vNullVector (&stCollidepoint);

    if (g_ulMode != 1)
    {

        g_ulSpoMask = g_ulOverRideRayTraceSpoMask;
        if (hSector1 == NULL)
        {

            HIE_bIntersectSegmentWithFirstSuperObject(&g_stCollideParameterPoint, &g_stCollideParameterVector, SECT_hFatherSector, &g_stCollideResultPoint, &g_stCollideResultVector, &g_hSuperObjectHit);
        }
        else
        {

            HIE_bIntersectSegmentWithFirstSuperObject(&g_stCollideParameterPoint, &g_stCollideParameterVector, hSector1, &g_stCollideResultPoint, &g_stCollideResultVector, &g_hSuperObjectHit);

            SECT_M_ForEachGraphicNodeInGraphicInteractionList(hSector1, hList, i)
            {

                if (SCT_fn_wGetModeInGraphicList(hList) == C_SECT_ModeLookOnly)
                    break;
                hSector = SECT_GetSectorInGraphicList(hList);

                if (!SECT_fn_bIsThisSectorVirtual(hSector))
                {
                    HIE_bIntersectSegmentWithFirstSuperObject(&g_stCollideParameterPoint, &g_stCollideParameterVector, hSector, &g_stCollideResultPoint, &g_stCollideResultVector, &g_hSuperObjectHit);
                }
            }
        }

        if (g_ulMode == 0)
        {
            return;
        }
    }

    g_ulSpoMask = 0;

    SECT_M_ForEachCharListInSector(hSector1,hCharacterList,i)
    {
        hCurrentPerso = SECT_GetCharacterInList(hCharacterList);

        if (hCurrentPerso != hSender)
        {
            if ( (fn_ulStandardGameGetCustomBitsSO(hCurrentPerso) & GAM_C_CustBitRayHit) &&
                (fn_bf1StandardGameGetIsActive(M_GetMSHandle(hCurrentPerso,StandardGame))) )
            {
                if (HIE_bIntersectSegmentWithFirstSuperObject (&g_stCollideParameterPoint, &g_stCollideParameterVector,hCurrentPerso,&g_stCollideResultPoint, &g_stCollideResultVector, &hSuperObjectHit))
                {
                    bDynamCollide = TRUE;

                    while (HIE_fn_bIsSuperObjectValid (hSuperObjectHit) && HIE_fn_ulGetSuperObjectType(hSuperObjectHit)!=HIE_C_ulActor)
                    {

                        hSuperObjectHit = HIE_fn_hGetSuperObjectFather(hSuperObjectHit);
                    }

                    if (HIE_fn_bIsSuperObjectValid (hSuperObjectHit))
                        g_hSuperObjectHit = hSuperObjectHit;
                }
            }
        }
    }

    SECT_M_ForEachActivityNodeInActivityInteractionList(hSector1,hInterList,i)
    {
        MTH3D_tdstVector     stMin, stMax;
        SECT_tdxHandleOfSectorObject hSectorObject;

        hSector = SECT_GetSectorInActivityList(hInterList);
        hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hSector);

        SECT_fn_vGetMinPointInBorder(hSectorObject, &stMin);
        SECT_fn_vGetMaxPointInBorder(hSectorObject, &stMax);
        if (INT_fn_bDetectIntersectSegmentWithBox(&g_stCollideParameterPoint, &g_stCollideParameterVector, &stMin, &stMax, NULL))
        {

            SECT_M_ForEachCharListInSector(hSector,hCharacterList,j)
            {
                hCurrentPerso = SECT_GetCharacterInList(hCharacterList);
                if (hCurrentPerso != hSender)
                {
                    if ( (fn_ulStandardGameGetCustomBitsSO(hCurrentPerso) & GAM_C_CustBitRayHit) &&
                        (fn_bf1StandardGameGetIsActive(M_GetMSHandle(hCurrentPerso,StandardGame))) )
                    {
                        if (HIE_bIntersectSegmentWithFirstSuperObject (&g_stCollideParameterPoint, &g_stCollideParameterVector,hCurrentPerso,&g_stCollideResultPoint, &g_stCollideResultVector, &hSuperObjectHit))
                        {

                            while (HIE_fn_bIsSuperObjectValid (hSuperObjectHit) && HIE_fn_ulGetSuperObjectType(hSuperObjectHit)!=HIE_C_ulActor)
                            {

                                hSuperObjectHit = HIE_fn_hGetSuperObjectFather(hSuperObjectHit);
                            }

                            if (HIE_fn_bIsSuperObjectValid (hSuperObjectHit))
                                g_hSuperObjectHit = hSuperObjectHit;
                        }
                    }
                }
            }
        }
    }
}

/* 0x00474A00 */
tdstNodeInterpret *__cdecl fn_p_stCode4VitessePadAnalogique(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

  switch(eFuncId)
  {
	case eFunc_VitessePadAnalogique:
	  {
		long				lSpeedFromIA;
		MTH_tdxReal			xXvalue,
							xYvalue,
							xSpeedX,
							xSpeedY;
		MTH3D_tdstVector	stSpeedVector;

		M_EvalNextParameter(p_stValue);
		xYvalue = MTH_M_xNeg( M_ReturnParam_xValue(p_stValue) );

		M_EvalNextParameter(p_stValue);
		xXvalue = MTH_M_xNeg( M_ReturnParam_xValue(p_stValue) );

		M_EvalNextParameter(p_stValue);
		lSpeedFromIA = M_ReturnParam_lValue(p_stValue);

		xSpeedX = MTH_M_xMul( lSpeedFromIA, MTH_M_xDiv( xXvalue, 100 ) );

		xSpeedY = MTH_M_xMul( lSpeedFromIA, MTH_M_xDiv( xYvalue, 100 ) );

		MTH3D_M_vNullVector( &stSpeedVector );
		MTH3D_M_vSetXofVector( &stSpeedVector, xSpeedX );
		MTH3D_M_vSetZofVector( &stSpeedVector, xSpeedY );
		MTH3D_M_vNormalizeVector( &stSpeedVector, &stSpeedVector )
		MTH3D_M_vMulScalarVector( &stSpeedVector, lSpeedFromIA, &stSpeedVector );

		M_Full_GetSetParam_p_stVertex( p_stValue, &stSpeedVector );
	  }
	  return p_stTree;
	  break;

	default:
		break;

  }

  return(p_stTree);

}

/* 0x00474B60 */
tdstNodeInterpret *__cdecl fn_p_stCode4LitCentreZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hPerso;
  ACP_tdxHandleOfObject			hGeoObj;
  long							lZoneNumber;
  MTH3D_tdstVector				stVectorMin,
								stVectorMax;
  ACP_tdxIndex					xMaxPoint,
								xMinPoint;

  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

   fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

  M_EvalNextParameter( &stParam );
  lZoneNumber = (long) M_GetSetParam_lZDMIdValue( &stParam );

  switch( eFuncId )
  {
	case eFunc_LitCentreZDM:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitCentreZDE:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZde, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitCentreZDD:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	default:

		  M_AIFatalError(E_uwAIFatalNotValidFunction);
		  return(p_stTree);
		  break;
  }

  if( hGeoObj )
  {
	switch( *hGeoObj->d_xListOfElementsTypes )
	{
	  case GEO_C_xElementPoints:
	  case GEO_C_xElementSpheres:
		  {

			M_Full_GetSetParam_p_stVertex( p_stValue, &hGeoObj->d_stListOfPoints[0] );
		  }
		  break;

	  case GEO_C_xElementAlignedBoxes:
		  {

			GEO_vGetMinMaxPointOfIndexedAlignedBox( hGeoObj, 0, 0, &xMinPoint, &xMaxPoint );

			GEO_vGetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );
			GEO_vGetPointOfObject( hGeoObj, &stVectorMax, xMaxPoint );

			MTH3D_M_vMiddleVector( &stVectorMin, &stVectorMin, &stVectorMax );

			M_Full_GetSetParam_p_stVertex( p_stValue, &stVectorMin );
		  }
		  break;

	  default:
		  {

			MTH3D_M_vNullVector( &stVectorMin );
			M_Full_GetSetParam_p_stVertex( p_stValue, &stVectorMin );
		  }
		  break;
	}
  }
  else
  {

	  MTH3D_M_vNullVector( &stVectorMin );
	  M_Full_GetSetParam_p_stVertex( p_stValue, &stVectorMin );
  }

  return(p_stTree);

}

/* 0x00474D40 */
tdstNodeInterpret *__cdecl fn_p_stCode4LitDimensionZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hPerso;
  ACP_tdxHandleOfObject			hGeoObj;
  long							lZoneNumber;
  MTH3D_tdstVector				stVectorMin,
								stVectorMax;
  ACP_tdxIndex					xMaxPoint,
								xMinPoint;

  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

   fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

  M_EvalNextParameter( &stParam );
  lZoneNumber = (long) M_GetSetParam_lZDMIdValue( &stParam );

  switch( eFuncId )
  {
	case eFunc_LitDimensionZDM:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitDimensionZDE:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZde, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitDimensionZDD:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	default:
		{

		  M_AIFatalError(E_uwAIFatalNotValidFunction);
		  return(p_stTree);
		  break;
		}
  }

  if( hGeoObj )
  {
	switch( *hGeoObj->d_xListOfElementsTypes )
	{
	  case GEO_C_xElementSpheres:
		  {
			MTH_tdxReal xRadius;
			xRadius = GEO_xGetRadiusOfIndexedSphere(hGeoObj, 0, 0);
			MTH3D_M_vSetVectorElements(&stVectorMin, xRadius, xRadius, xRadius);
		  }
		  break;

	  case GEO_C_xElementAlignedBoxes:
		  {

			GEO_vGetMinMaxPointOfIndexedAlignedBox( hGeoObj, 0, 0, &xMinPoint, &xMaxPoint );

			GEO_vGetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );
			GEO_vGetPointOfObject( hGeoObj, &stVectorMax, xMaxPoint );

			MTH3D_M_vSetVectorElements(&stVectorMin,
										MTH_M_xAbs(MTH_M_xSub(stVectorMin.xX,stVectorMax.xX)),
										MTH_M_xAbs(MTH_M_xSub(stVectorMin.xY,stVectorMax.xY)),
										MTH_M_xAbs(MTH_M_xSub(stVectorMin.xZ,stVectorMax.xZ)));
		  }
		  break;

	  default:
		  {

			MTH3D_M_vNullVector( &stVectorMin );
		  }
		  break;
	}
  }
  else
  {
	  MTH3D_M_vNullVector( &stVectorMin );
  }

  M_Full_GetSetParam_p_stVertex( p_stValue, &stVectorMin );
  return(p_stTree);

}

/* 0x00474EF0 */
tdstNodeInterpret *__cdecl fn_p_stCode4LitAxeZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hPerso;
  ACP_tdxHandleOfObject			hGeoObj;
  long							lZoneNumber,
								lLocalGlobal;
  MTH_tdxReal					fMinX,
								fMinY,
								fMinZ,
								fMaxX,
								fMaxY,
								fMaxZ;
  MTH3D_tdstVector				stVectorMin,
								stVectorMax,
								stAxisVector;
  ACP_tdxIndex					xMaxPoint,
								xMinPoint;

  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

  M_EvalNextParameter( &stParam );
  lZoneNumber = (long) M_GetSetParam_lZDMIdValue( &stParam );

  M_EvalNextParameter(p_stValue);
  lLocalGlobal = M_GetSetParam_lValue(p_stValue);

  switch( eFuncId )
  {
	case eFunc_LitAxeZDM:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitAxeZDE:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZde, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitAxeZDD:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	default:
		{

		  M_AIFatalError(E_uwAIFatalNotValidFunction);
		  return(p_stTree);
		  break;
		}
  }

  MTH3D_M_vNullVector( &stAxisVector );

  if( hGeoObj )
  {
	switch( *hGeoObj->d_xListOfElementsTypes )
	{
	  case GEO_C_xElementAlignedBoxes:
		  {

			GEO_vGetMinMaxPointOfIndexedAlignedBox( hGeoObj, 0, 0, &xMinPoint, &xMaxPoint );

			GEO_vGetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );
			GEO_vGetPointOfObject( hGeoObj, &stVectorMax, xMaxPoint );

			MTH3D_M_vGetVectorElements(&fMinX,&fMinY,&fMinZ,&stVectorMin);
			MTH3D_M_vGetVectorElements(&fMaxX,&fMaxY,&fMaxZ,&stVectorMax);

			fMaxX -= fMinX;
			fMaxY -= fMinY;
			fMaxZ -= fMinZ;

			if ( fMaxX>fMaxY && fMaxX>fMaxZ )
			{
				MTH3D_M_vSetXofVector( &stAxisVector, MTH_C_ONE );
			}

			if ( fMaxY>fMaxX && fMaxY>fMaxZ )
			{
				MTH3D_M_vSetYofVector( &stAxisVector, MTH_C_ONE );
			}

			if ( fMaxZ>fMaxX && fMaxZ>fMaxY )
			{
				MTH3D_M_vSetZofVector( &stAxisVector, MTH_C_ONE );
			}
		  }
		  break;

	  default:
		  {

			MTH3D_M_vNullVector( &stVectorMin );
		  }
		  break;
	}
  }
  else
  {

	MTH3D_M_vNullVector( &stVectorMin );
  }

  if ( lLocalGlobal == TRUE )
  {
	GEO_tdxHandleToMatrix hMatrix;

	hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso);

	POS_fn_vRotateVector(&stAxisVector,hMatrix, &stAxisVector);
  }

  M_Full_GetSetParam_p_stVertex( p_stValue, &stAxisVector );

  return(p_stTree);

}

/* 0x004750F0 */
tdstNodeInterpret *__cdecl fn_p_stCode4VecteurPointAxe(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

    tdstGetSetParam    stParam1, stParam2, stParam3;
    MTH3D_tdstVector      stvVector, stdVector, stOMVector, *p_stMVector, *p_stOVector, *p_stuVector;
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);

    M_EvalNextParameter( &stParam1 );
    p_stMVector = &M_GetSetParam_stVectorValue( &stParam1 );

    M_EvalNextParameter( &stParam2 );
    p_stOVector = &M_GetSetParam_stVectorValue( &stParam2 );

    M_EvalNextParameter( &stParam3 );
    p_stuVector = &M_GetSetParam_stVectorValue( &stParam3 );

    switch( eFuncId )
    {
    case eFunc_VecteurPointSegment:
        {
            MTH_tdxReal xNormOP, xNormV;
            MTH3D_tdstVector stPVector = *p_stuVector;

            MTH3D_M_vSubVector( &stOMVector, p_stMVector, p_stOVector );

            MTH3D_M_vSubVector(p_stuVector, p_stuVector, p_stOVector);
            if
            (
                /* 0x0049cca0 */
                MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(p_stuVector), AI_VPAX_xEpsilon)
                && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(p_stuVector), AI_VPAX_xEpsilon)
                && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetZofVector(p_stuVector), AI_VPAX_xEpsilon)
            )
            {

                MTH3D_M_vNegVector(&stdVector, &stOMVector);
            }
            else
            {

                xNormOP = MTH3D_M_xNormVector(p_stuVector);
                MTH3D_M_vNormalizeVector(p_stuVector, p_stuVector);

                xNormV = MTH3D_M_xDotProductVector(&stOMVector, p_stuVector);

                if ( MTH_M_bLessZero(xNormV) )
                {

                    MTH3D_M_vNegVector(&stdVector, &stOMVector);
                }
                else
                {

                    MTH3D_M_vMulScalarVector(&stvVector, xNormV, p_stuVector);

                    if ( MTH_M_bGreater(xNormV, xNormOP))
                    {

                        MTH3D_M_vSubVector( &stdVector, &stPVector, p_stMVector);
                    }
                    else
                    {

                        MTH3D_M_vSubVector( &stdVector, &stvVector, &stOMVector);
                    }
                }
            }
        }
        break;

    case eFunc_VecteurPointAxe:
        {

            MTH3D_M_vSubVector( &stOMVector, p_stMVector, p_stOVector );

            if
            (
                /* 0x0049cca0 */
                MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(p_stuVector), AI_VPAX_xEpsilon)
                && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(p_stuVector), AI_VPAX_xEpsilon)
                && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetZofVector(p_stuVector), AI_VPAX_xEpsilon)
            )
            {

                MTH3D_M_vNullVector(&stdVector);
            }
            else
            {
                MTH_tdxReal xTmp;
                MTH3D_M_vNormalizeVector(p_stuVector, p_stuVector);
                xTmp = MTH3D_M_xDotProductVector(&stOMVector, p_stuVector);
                MTH3D_M_vMulScalarVector(&stvVector, xTmp, p_stuVector);

                MTH3D_M_vSubVector( &stdVector, &stvVector, &stOMVector);
            }
        }
        break;

    default:
        {

            M_AIFatalError(E_uwAIFatalNotValidFunction);
            return(p_stTree);
            break;
        }
    }

    M_Full_GetSetParam_p_stVertex( p_stValue, &stdVector );

    return(p_stTree);
}

/* 0x004754D0 */
tdstNodeInterpret *__cdecl fn_p_stCode4LitPositionZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hPerso;
  ACP_tdxHandleOfObject			hGeoObj;
  long							lZoneNumber;
  MTH3D_tdstVector				stVectorMin;
  ACP_tdxIndex					xMaxPoint,
								xMinPoint;

  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

  M_EvalNextParameter( &stParam );
  lZoneNumber = (long) M_GetSetParam_lZDMIdValue( &stParam );

  switch( eFuncId )
  {
	case eFunc_LitPositionZDM:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitPositionZDE:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZde, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	case eFunc_LitPositionZDD:

		  hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1), hPerso );
		  break;

	default:
		{

		  M_AIFatalError(E_uwAIFatalNotValidFunction);
		  return(p_stTree);
		  break;
		}
  }

	if( hGeoObj )
	{
		switch( *hGeoObj->d_xListOfElementsTypes )
		{
		case GEO_C_xElementPoints:
		case GEO_C_xElementSpheres:
			M_Full_GetSetParam_p_stVertex( p_stValue, &hGeoObj->d_stListOfPoints[0] );
			return(p_stTree);
			break;

		case GEO_C_xElementAlignedBoxes:
		case GEO_C_xElementCones:

			GEO_vGetMinMaxPointOfIndexedAlignedBox ( hGeoObj, 0, 0, &xMinPoint, &xMaxPoint );

			GEO_vGetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );

			M_Full_GetSetParam_p_stVertex( p_stValue, &stVectorMin );
			return(p_stTree);
			break;
		}
	}

	return(p_stTree);

}

/* 0x00475610 */
tdstNodeInterpret *__cdecl fn_p_stCode4VitesseHorizontaleDuPerso(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  DNM_tdstReport *p_stDynamReport;

  MTH_tdxReal xValue = 0;

  enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  if ( (p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso)) == NULL )
  {
	return p_stTree;
  }

  switch(eFuncId)
  {
	case eFunc_VitesseHorizontaleDuPerso:
		{

		  M_Full_GetSetParam_Float(p_stValue, xValue );
		  return(p_stTree);
		  break;
		}

	case eFunc_VitesseVerticaleDuPerso:
		{

		  M_Full_GetSetParam_Float(p_stValue, xValue );
		  return(p_stTree);
		  break;
		}

	default:
		break;
  }

  M_AIFatalError(E_uwAIFatalNotValidFunction);

  return(p_stTree);
}

extern int		TEXT_gai_IntParameters[10];

extern float	TEXT_gaf_FloatParameters[10];

/* 0x00475680 */
tdstNodeInterpret *__cdecl fn_p_stCode4TextAffiche(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam    stParam;
    long ulEvent = 0 ;
    tdstEngineObject              *p_stEngineObject        = NULL ;
    HIE_tdxHandleToSuperObject    p_SuperObjPersoGenerated = NULL ,
    p_SuperObjPersoTreated   = NULL;
    MS_tdxHandleToDynam           h_Dynam                  = NULL ;
    POS_tdstCompletePosition *hPersoGlobalMatrix = NULL;
    tdstTfmtStatus        stStatus;
    MTH3D_tdstVector      stVertex, stTextPosition;
    MTH_tdxReal           xPosX = MTH_C_ZERO, xPosY = MTH_C_ZERO, xPosZ = MTH_C_ZERO;
    long                  lPosX, lPosY, lPosZ;
    long                  lStart = 0, lEnd = -1;
    MTH_tdxReal           xxPosX, xxPosY, xxPosZ;
    unsigned long         ulTimer = 0, ulDeltaTimer = 0;
    unsigned long         ulDelay;
    char                 *p_szString = NULL, szCopy[600];
    char                  asz_Num[20];
    unsigned char         ucPersoId, ucNumberOfCurrentTextAffiche = 0, ucDelayId;
    short                 wPositionInString = 0;
    ACP_tdxBool bFirstTime  = TRUE ;

    ucPersoId = (unsigned char) M_ucVarIdInterpret(p_stTree);
    M_EvalNextParameter(&stParam);
    p_SuperObjPersoTreated = M_GetSetParam_p_stEngineObjValue(&stParam) ? M_GetSetParam_p_stSupObjValue(&stParam) : NULL;

    M_EvalNextParameter(&stParam);
    p_stEngineObject = M_GetSetParam_p_stEngineObjValue(&stParam);

    M_EvalNextParameter(&stParam);
    stTextPosition = M_GetSetParam_stVectorValue(&stParam);
    MTH3D_M_vGetVectorElements( &lPosX, &lPosY, &lPosZ, &stTextPosition);
    MTH3D_M_vGetVectorElements( &xxPosX, &xxPosY, &xxPosZ, &stTextPosition);

    M_EvalNextParameter(&stParam);
    p_szString = fn_szGetStringFromTextOrStringParam(&stParam);
    if (p_szString == NULL)
        p_szString = "No Text";

    if ( *p_szString == '/' && *(p_szString+1) == '-' )
    {
        char *szCur ;
        long i ;

        i = 0 ;
        szCur = p_szString + 2 ;
        switch ( *szCur )
        {
        case 'W' :
        case 'w' :
            TFMT_vUpdateSpacingTable(szCur+1);
            break ;

        case 'Z' :
        case 'z' :
            TFMT_vUpdateScaleTable(szCur+1);
            break ;
        }

        M_Full_GetSetParam_Integer(p_stValue, ulEvent );
        return fn_p_stSkipThisArgument(p_stTree) ;
    }
    SAF_M_AssertWithMsg(strlen(p_szString) < sizeof(szCopy),  "Erreur Interne: la fonction ne peut traiter une chaine aussi longue");

    strcpy(szCopy, p_szString);

    {
        char	*psz_Temp, *psz_Copy;
        int		i_Num;

        psz_Copy = szCopy;
        psz_Temp = p_szString;
        while(*psz_Temp)
        {
            if(psz_Temp[0] == '/')
            {
                if(psz_Temp[1] == '%')
                {
                    switch(psz_Temp[2])
                    {

                    case 'i':
                    case 'I':
                        i_Num = atoi(psz_Temp + 3);
                        _itoa(TEXT_gai_IntParameters[i_Num], asz_Num, 10);
                        strcpy(psz_Copy, asz_Num);
                        psz_Copy += strlen(asz_Num);
                        while(*psz_Temp != ':')
                            psz_Temp++;
                        psz_Temp++;
                        continue;
                        break;

                    case 'f':
                    case 'F':
                        i_Num = atoi(psz_Temp + 3);
                        sprintf(asz_Num, "%.3f", TEXT_gaf_FloatParameters[i_Num]);
                        strcpy(psz_Copy, asz_Num);
                        psz_Copy += strlen(asz_Num);
                        while(*psz_Temp != ':')
                            psz_Temp++;
                        psz_Temp++;
                        continue;
                        break;
                    }
                }
            }
            *psz_Copy++ = *psz_Temp++;
        }
        *psz_Copy = 0;
        p_szString = szCopy ;
    }

    ucDelayId = (unsigned char) M_ucVarIdInterpret(p_stTree);
    M_EvalNextParameter(&stParam);
    ulDelay = M_GetSetParam_ulValue(&stParam);

    if ( p_SuperObjPersoTreated != NULL )
    {

        ucNumberOfCurrentTextAffiche = TFMT_ucNumberOfCurrentTextAffiche( p_SuperObjPersoTreated );

        wPositionInString = g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].wCurrentLetterInString;

        bFirstTime = g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].bFirstInit;
        ulEvent = g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulEvent;

        if ( wPositionInString >= (short)strlen(p_szString) )
        {

            M_Full_GetSetParam_Integer(p_stValue, ulEvent );
            return(p_stTree);
        }
    }

    if (p_SuperObjPersoTreated==NULL)
    {
        MTH3D_M_vFillVector( &stVertex, MTH_C_ONE );

        if (p_stEngineObject!= NULL)
        {
            if (fn_ucIsAnAlwaysModel(p_stEngineObject))
            {
                POS_tdstCompletePosition stMatrix;

                int otObjectModelType = M_ObjectGetModelType(p_stEngineObject);

                POS_fn_vSetIdentityMatrix(&stMatrix);
                POS_fn_vSetTranslationVector(&stMatrix, &stVertex);

                p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, p_SuperObjPerso, 0, &stMatrix);

                if ( p_SuperObjPersoGenerated != NULL )
                {
                    register unsigned long ulTmpDelay = ulDelay;

                    fn_v3dDataSetFlagEndState(M_GetMSHandle(p_SuperObjPersoGenerated,3dData),TRUE);

                    ucNumberOfCurrentTextAffiche = TFMT_ucSetNumber4CurrentTextAffiche();

                    ulTimer = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
                    g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].ulTimer = ulTimer;

                    g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].ulCurrentDelay = ulDelay;

                    gp_SuperObjPersoGenerated[ucNumberOfCurrentTextAffiche] = p_SuperObjPersoGenerated;

                    M_Full_GetSetParam_Perso(&stParam, p_SuperObjPersoGenerated);
                    ucPersoId = fn_ucSetDsgVar(ucPersoId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam);

                    if ( !ulDelay )
                    {
                        wPositionInString = -1;
                        ulEvent = TFMT_wPositionModulesAccordingToText2(&stStatus, p_SuperObjPersoGenerated, p_szString, lStart, lEnd, &bFirstTime, &wPositionInString, &ulDelay);
                        wPositionInString = strlen(p_szString);
                    }
                    else
                    {
                        ulEvent = TFMT_wPositionModulesAccordingToText2(&stStatus, p_SuperObjPersoGenerated, p_szString, lStart, lEnd, &bFirstTime, &wPositionInString, &ulDelay);
                    }

                    if( ulDelay != ulTmpDelay )
                    {
                        if((int) ulDelay < 0)
                            ulDelay = -((int)ulDelay);
                        else
                            g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulCurrentDelay = ulDelay;
                    }

                    TEXT_vComputeLengthOgString(p_szString,&stStatus);

                    h_Dynam = M_GetMSHandle(p_SuperObjPersoGenerated,Dynam);

                    hPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPersoGenerated);

                    if(TEXT_gc_ViewportFixed)
                    {
                        float xScaleW = (float)AI_TA_dwScreenWidth  * AI_TA_xInv640;
                        float xScaleH = (float)g_stEngineStructure.stFixViewportAttr.dwHeight * AI_TA_xInv480;

                        HIE_fn_SO_vSetSuperimposedFlag(p_SuperObjPersoGenerated);
                        /* the retail compiler divides by the constant as a product by its
                         * inverse, the float 0.001 (MTH/MTH_def.h; docs/DEVIATIONS.md 63) */
                        xPosY = MTH_M_xMul( MTH_M_xLongToReal(lPosY), MTH_M_xConstFloatToReal(0.001f) ) ;
                        xPosZ = MTH_M_xMul( MTH_M_xLongToReal(lPosZ), MTH_M_xConstFloatToReal(0.001f) );
                        if ( stStatus.cJustificationMode == 'c' )
                        {
                            xPosX = MTH_M_xDiv( MTH_M_xConstFloatToReal(500.0f), MTH_M_xConstFloatToReal(1000.0f) );
                            GLI_vGet3DVertexFromScreenPos( &g_stEngineStructure.stFixViewportAttr, &stVertex, xPosX, xPosY, xPosZ);
                            /* the retail compiler keeps the chain on the x87 stack (53 bits) and
                             * rounds once, at the store (MTH/MTH_def.h; docs/DEVIATIONS.md 85) */
                            stVertex.xX = (MTH_tdxReal)( ( (double)stVertex.xX - (double)stStatus.xScreenWidth * AI_TA_xHalf ) * xScaleW );
                        }
                        else
                        {
                            xPosX = MTH_M_xMul( MTH_M_xLongToReal(lPosX), MTH_M_xConstFloatToReal(0.001f) ) ;
                            GLI_vGet3DVertexFromScreenPos( &g_stEngineStructure.stFixViewportAttr, &stVertex, xPosX, xPosY, xPosZ);
                        }

                        hPersoGlobalMatrix->ulType = 4;
                        hPersoGlobalMatrix->stTransformMatrixPriv.stCol_0.xX = xScaleW;
                        hPersoGlobalMatrix->stTransformMatrixPriv.stCol_2.xZ = xScaleH;
                    }
                    else
                    {
                        HIE_fn_SO_vClearSuperimposedFlag(p_SuperObjPersoGenerated);
                        stVertex.xX = xxPosX;
                        stVertex.xY = xxPosY;
                        stVertex.xZ = xxPosZ;
                    }

                    POS_fn_vSetTranslationVector(hPersoGlobalMatrix, &stVertex);
                    if ( h_Dynam )
                    {
                        DNM_tdstDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);   /* 0x419B90 */
                        MEC_vInitTranslation( p_stDynamics, p_SuperObjPersoGenerated, &stVertex );
                    }

                    HIE_fn_vComputeNewRelativeMatrix(p_SuperObjPersoGenerated);

                    PLA_fn_vRefreshGlobalMatrixUnderCharacter(p_SuperObjPersoGenerated);

                }
            }
        }
    }
    else
    {

        {

            ulTimer      = g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulTimer;
            ulDeltaTimer = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-ulTimer;

            p_SuperObjPersoGenerated = p_SuperObjPersoTreated;
            bFirstTime               = g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].bFirstInit;

            if ( ulDeltaTimer>=ulDelay)
            {
                unsigned long ulTmpDelay = g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulCurrentDelay;
                ulDelay = ulTmpDelay;

                if (!ulDelay)
                {
                    while( (wPositionInString<(short)strlen(p_szString)) && (!ulDelay) )
                    {
                        ulEvent = TFMT_wPositionModulesAccordingToText2(&stStatus, p_SuperObjPersoGenerated, p_szString, lStart, lEnd, &bFirstTime, &wPositionInString, &ulDelay);
                    }
                }
                else
                {
                    ulEvent = TFMT_wPositionModulesAccordingToText2(&stStatus, p_SuperObjPersoGenerated, p_szString, lStart, lEnd, &bFirstTime, &wPositionInString, &ulDelay);
                }
                g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulTimer = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;

                if( ulDelay != ulTmpDelay )
                {
                    if((int) ulDelay < 0)
                        ulDelay = -((int)ulDelay);
                    else
                        g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulCurrentDelay = ulDelay;
                }
                g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulTimer = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
            }
            else
            {
                if (ulEvent)
                {
                    register unsigned long  ulTmpDelay = g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulCurrentDelay;
                    unsigned long  ulCptDelay = ulTmpDelay;

                    ulEvent = TFMT_wPositionModulesAccordingToText2(&stStatus, p_SuperObjPersoGenerated, p_szString, lStart, lEnd, &bFirstTime, &wPositionInString, &ulCptDelay);
                    if( ulCptDelay != ulTmpDelay )
                    {
                        if((int) ulCptDelay < 0)
                            ulCptDelay = -((int)ulCptDelay);
                        else
                            g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulCurrentDelay = ulCptDelay;
                        ulDelay = ulCptDelay;
                    }
                }
            }
        }
    }

    g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].bFirstInit             = bFirstTime;
    g_stInfoTextAffiche[ ucNumberOfCurrentTextAffiche ].ulEvent                = ulEvent;
    g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].wCurrentLetterInString = wPositionInString;

    M_Full_GetSetParam_Integer( &stParam, ulDelay );
    ucDelayId = fn_ucSetDsgVar(ucDelayId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam);

    M_Full_GetSetParam_Integer(p_stValue, ulEvent);
    return(p_stTree);
}

/* 0x00475F90 */
tdstNodeInterpret *__cdecl fn_p_stCode4PointsDair(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	MTH_tdxReal		xValue = MTH_C_ZERO;
	MTH_tdxReal     xNumberOfAirPoints;
	MTH_tdxReal     xSign = MTH_C_ONE;
	tdstGetSetParam stParam;
	enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

	switch(eFuncId)
	{
		case eFunc_LitPointsDair:

			xValue = stExtendDatas4Ray.xAirPoints4Ray;
			break;

		case eFunc_LitPointsDairMax:

			xValue = stExtendDatas4Ray.xAirPointsMax4Ray;
			break;

		case eFunc_EnleveEtLitPointsDair:
			xSign = MTH_C_MinusONE;

		case eFunc_AjouteEtLitPointsDair:
			{

				M_EvalNextParameter( &stParam );
				SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(M_ReturnParam_xValue( &stParam ), MTH_C_ZERO), "On ne peut manipuler que des points d'air positifs!");
				xNumberOfAirPoints = MTH_M_xMul(xSign, M_ReturnParam_xValue( &stParam ));

				xValue = MTH_M_xAdd(stExtendDatas4Ray.xAirPoints4Ray, xNumberOfAirPoints);

				if ( MTH_M_bGreater(xValue, stExtendDatas4Ray.xAirPointsMax4Ray) )
					xValue = stExtendDatas4Ray.xAirPointsMax4Ray;
				else if ( MTH_M_bLessZero(xValue) )
					xValue = MTH_C_ZERO;

				stExtendDatas4Ray.xAirPoints4Ray = xValue;
			}
			break;

		case eFunc_EnleveEtLitPointsDairMax:
			xSign = MTH_C_MinusONE;

		case eFunc_AjouteEtLitPointsDairMax:
			{

				M_EvalNextParameter( &stParam );
				SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(M_ReturnParam_xValue( &stParam ), MTH_C_ZERO), "On ne peut manipuler que des points d'air positifs!");
				xNumberOfAirPoints = MTH_M_xMul(xSign, M_ReturnParam_xValue( &stParam ));

				xValue = MTH_M_xAdd(stExtendDatas4Ray.xAirPointsMax4Ray, xNumberOfAirPoints);

				if ( MTH_M_bLessZero(xValue) )
					xValue = MTH_C_ZERO;
				if ( MTH_M_bLess(xValue, stExtendDatas4Ray.xAirPoints4Ray) )
					stExtendDatas4Ray.xAirPoints4Ray = xValue;

				stExtendDatas4Ray.xAirPointsMax4Ray = xValue;
			}
			break;

		default:
			  return(p_stTree);
		  break;
  }

  M_Full_GetSetParam_Float(p_stValue, xValue );
  return(p_stTree);
}

/* 0x00476130 */
tdstNodeInterpret *__cdecl fn_p_stCode4PointsDeMagie(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  long lValue=0,
	   lNumberOfMagicPoints;
  tdstGetSetParam stParam		;
  enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

  switch(eFuncId)
  {
	case eFunc_LitPointsDeMagie:

	  lValue = stExtendDatas4Ray.iMagicPoints4Ray;
	  break;

	case eFunc_LitPointsDeMagieMax:

	  lValue = stExtendDatas4Ray.iMagicPointsMax4Ray;
	  break;

	case eFunc_AjouteEtLitPointsDeMagie:
		{

		  M_EvalNextParameter( &stParam );

		  lNumberOfMagicPoints = M_ReturnParam_lValue( &stParam );
		  SAF_M_AssertWithMsg(lNumberOfMagicPoints >= 0, "On ne peut manipuler que des points de magie positifs!");

		  stExtendDatas4Ray.iMagicPoints4Ray += lNumberOfMagicPoints;

		  if ( stExtendDatas4Ray.iMagicPoints4Ray > stExtendDatas4Ray.iMagicPointsMax4Ray )
			  stExtendDatas4Ray.iMagicPoints4Ray = stExtendDatas4Ray.iMagicPointsMax4Ray;

		  lValue = stExtendDatas4Ray.iMagicPoints4Ray;
		}
		break;

	case eFunc_AjouteEtLitPointsDeMagieMax:
		{

		  M_EvalNextParameter( &stParam );

		  lNumberOfMagicPoints = M_ReturnParam_lValue( &stParam );
		  SAF_M_AssertWithMsg(lNumberOfMagicPoints >= 0, "On ne peut manipuler que des points de magie positifs!");

		  stExtendDatas4Ray.iMagicPointsMax4Ray += lNumberOfMagicPoints;

		  lValue = stExtendDatas4Ray.iMagicPointsMax4Ray;
		}
		break;

	case eFunc_EnleveEtLitPointsDeMagie:
		{

		  M_EvalNextParameter( &stParam );

		  lNumberOfMagicPoints = M_ReturnParam_lValue( &stParam );
		  SAF_M_AssertWithMsg(lNumberOfMagicPoints >= 0, "On ne peut manipuler que des points de magie positifs!");

		  stExtendDatas4Ray.iMagicPoints4Ray -= lNumberOfMagicPoints;

		  if ( stExtendDatas4Ray.iMagicPoints4Ray < 0 )
			stExtendDatas4Ray.iMagicPoints4Ray = 0;

		  lValue = stExtendDatas4Ray.iMagicPoints4Ray;
		}
		break;

	case eFunc_EnleveEtLitPointsDeMagieMax:
		{

		  M_EvalNextParameter( &stParam );

		  lNumberOfMagicPoints = M_ReturnParam_lValue( &stParam );
		  SAF_M_AssertWithMsg(lNumberOfMagicPoints >= 0, "On ne peut manipuler que des points de magie positifs!");

		  stExtendDatas4Ray.iMagicPointsMax4Ray -= lNumberOfMagicPoints;

		  if ( stExtendDatas4Ray.iMagicPointsMax4Ray < 0 )
			stExtendDatas4Ray.iMagicPointsMax4Ray = 0;

		  lValue = stExtendDatas4Ray.iMagicPointsMax4Ray;
		}
		break;

		default:
			  return(p_stTree);
		  break;
  }

  M_Full_GetSetParam_Integer(p_stValue, lValue );
  return(p_stTree);
}

/* 0x476300 */
HIE_tdxHandleToSuperObject fn_hGetClosestPersoInSector(
    HIE_tdxHandleToSuperObject _hCloserSO, MTH_tdxReal *_p_xBestDist, MTH_tdxReal *_p_xPrevWeight,
    HIE_tdxHandleToSuperObject _hMe, MTH3D_tdstVector *_p_stMyVector, MTH3D_tdstVector *_p_stActorSighting,
    POS_tdstCompletePosition *_p_stGlobToPerso, HIE_tdxHandleToSuperObject _hSector,
    unsigned long _ulFilterCustomBits, MTH_tdxReal _xXWeight, MTH_tdxReal _x2DWeight,
    MTH_tdxReal _x3DWeight, GMT_tdxMask _xMask, MTH_tdxReal _xCosXoY, MTH_tdxReal _xSinYoZ,
    enum tdeFuncId_ _eFuncId)
{
	SECT_tdxHandleOfElementLstCharacter hCharacterElement;
	HIE_tdstSuperObject *hCharacterSO;
	int j;
  MTH_tdxReal xTmp;
  MTH3D_tdstVector stVector;
  MS_tdxHandleToStandardGame hStdGame;

	SECT_M_ForEachCharListInSector(_hSector, hCharacterElement, j)
	{
		hCharacterSO = SECT_GetCharacterInList( hCharacterElement );

		if ( hCharacterSO != _hMe )
		{

			hStdGame = M_GetMSHandle(hCharacterSO,StandardGame);

			if( hStdGame &&
				!fn_bf1StandardGameGetIsDesactivateAtAll(hStdGame) &&
				( (fn_ulStandardGameGetCustomBits(hStdGame) & _ulFilterCustomBits) == _ulFilterCustomBits ) )
			{

				POS_fn_vGetTranslationVector( HIE_fn_hGetSuperObjectGlobalMatrix( hCharacterSO ), &stVector );
				if ( _xMask )
					fn_vInternGetZDxCenter(hCharacterSO, _xMask, C_ucTypeZde, TRUE, &stVector);

				if ( _eFuncId == eFunc_PersoLePlusProche )
		        {

					xTmp = MTH3D_M_xVectorGap(&stVector, _p_stMyVector);
					if ( MTH_M_bLess(xTmp, *_p_xBestDist) )
					{
						*_p_xBestDist = xTmp;
						_hCloserSO = hCharacterSO;
					}
				}

				else if ( _eFuncId == eFunc_NearerActorInFieldOfVision )
				{
					MTH3D_M_vSubVector ( &stVector, _p_stMyVector, &stVector );
					MTH3D_M_vNormalizeVector ( &stVector, &stVector );
					xTmp = MTH3D_M_xDotProductVector ( _p_stActorSighting, &stVector );
					if ( MTH_M_bGreater(xTmp, MTH_C_Inv2) )
					{
						xTmp = MTH3D_M_xVectorGap(&stVector, _p_stMyVector);
						if ( MTH_M_bLess(xTmp,*_p_xBestDist) )
						{
							*_p_xBestDist = xTmp;
							_hCloserSO = hCharacterSO;
						}
					}
				}
				else

				{
					MTH3D_tdstVector stTargetPosition;
					MTH_tdxReal	xNorm ,xX, xY, xZ, xWeight = MTH_C_ZERO;
					MTH_tdxReal	xNormXoY, xAngleYoZ ;

					POS_fn_vMulMatrixVertex(&stTargetPosition,_p_stGlobToPerso,&stVector);
					MTH3D_M_vGetVectorElements(&xX,&xY,&xZ,&stTargetPosition);

					stTargetPosition.xZ = MTH_C_ZERO;
					xNormXoY = MTH3D_M_xNormVector(&stTargetPosition);
					stTargetPosition.xZ = xZ;

					if ( xNormXoY )
						xAngleYoZ = MTH_M_xATan ( MTH_M_xDiv ( xZ , xNormXoY ) ) ;
					else
						xAngleYoZ = MTH_C_PiBy2 ;

					if
					(
						MTH_M_bGreater ( MTH_M_xNeg ( xY ) , MTH_M_xMul ( _xCosXoY , xNormXoY ) )
						&& MTH_M_bLess ( MTH_M_xSin ( xAngleYoZ ), _xSinYoZ )
					)
					{

						if ( MTH_M_bGreaterEqualZero ( xY ) )
						{
							if ( MTH_M_bEqualZero(xX) )
							{

								xWeight = MTH_C_InfinitMinus ;
							}
							else
							{

								xWeight = MTH_M_xNeg ( MTH_M_xAbs ( MTH_M_xDiv ( xY , xX ) ) ) ;
							}
						}
						else
						{

							if ( MTH_M_bEqualZero(xX) )
							{
								xWeight = MTH_C_InfinitPlus;
							}
							else
							{
  								xX = MTH_M_xAbs(xX);
								xNorm = MTH3D_M_xNormVector(&stTargetPosition);

								xWeight = MTH_M_xDiv(_xXWeight, xX);
								xWeight = MTH_M_xAdd(xWeight, MTH_M_xDiv(_x2DWeight, MTH_M_xSqrt(MTH_M_xAdd(MTH_M_xSqr(xX),MTH_M_xSqr(xY)))));
								xWeight = MTH_M_xAdd(xWeight, MTH_M_xDiv(_x3DWeight, xNorm));
							}
						}

						if ( MTH_M_bGreater(xWeight,*_p_xPrevWeight) )
						{
							*_p_xPrevWeight = xWeight;
							_hCloserSO = hCharacterSO;
						}
					}
				}
			}
		}
	}
	return _hCloserSO ;
}

/* 0x00476630 */
void fn_vInternGetZDxCenter(
    HIE_tdxHandleToSuperObject _hCharacter,
    GMT_tdxMask _xMask,
    unsigned char _ucZoneType,
    ACP_tdxBool _bInGlobalCoordinates,
    MTH3D_tdstVector *_p_stReturnVector
)
{
    long lI, lMax;
    ACP_tdxHandleOfObject hGeoObj;
    ACP_tdxBool bFoundOne = 0;

    lMax = fn_lGetZdxListNumberOfElements(_ucZoneType, _hCharacter);
    for ( lI = 0; lI < lMax; lI ++ )
    {
        hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex(_ucZoneType, (unsigned short)lI, _hCharacter);
        if ( hGeoObj && fn_hIsTypeExistsInGeoObj(hGeoObj, _xMask) && fn_hIsThisZoneActive(_hCharacter, _ucZoneType, (unsigned char) lI) )
        {
            if ( (bFoundOne = fn_vGetZoneCenter(hGeoObj, _p_stReturnVector)) != 0 )
            {
                if ( _bInGlobalCoordinates )
                {
                    POS_fn_vMulMatrixVertex(_p_stReturnVector,HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter),_p_stReturnVector);
                }
                else
                {
                    MTH3D_tdstMatrix stScaleMatrix;
                    POS_tdstCompletePosition *hGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter);

                    if ( !POS_fn_ulIsNotScaledMatrix(hGlobalMatrix) )
                    {
                        POS_fn_vGetScaleMatrix(
                            hGlobalMatrix,
                            &stScaleMatrix.stCol_0,
                            &stScaleMatrix.stCol_1,
                            &stScaleMatrix.stCol_2
                        );
                        MTH3D_M_vMulMatrixVector(_p_stReturnVector, &stScaleMatrix, _p_stReturnVector);
                    }
                }
                break;
            }
        }
    }

    if ( !bFoundOne )
    {
		PCS_tdxHandleToPhysicalCollSet hPhysicalCollideSet;
        CHN_tdxHandleToChannel hChannel;

        HIE_tdxHandleToSuperObject hModule;

        hChannel = fn_h3dDataGetFirstActiveChannel(M_GetMSHandle(_hCharacter,3dData));
        while (hChannel)
        {
            hModule = hChannel->hSupObject;
            if
            (
                hModule
                && ( (HIE_fn_ulGetSuperObjectType(hModule) & (HIE_C_ulPO | HIE_C_ulPO_Mirror)) )

                && ( ! ( HIE_M_xGetSuperObjectMember(hModule, ulFlags) & HIE_C_Flag_ulHidden ) )
            )
            {
				hPhysicalCollideSet = PO_fn_hGetCollideSet( (PO_tdxHandleToPhysicalObject)HIE_fn_hGetSuperObjectObject(hModule) );
                switch ( _ucZoneType )
                {
                case C_ucTypeZde:
                    hGeoObj = PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(hPhysicalCollideSet);
                    break;

                case C_ucTypeZdd:
                    hGeoObj = PCS_fn_hGetZddGeoObjOfPhysicalCollSet(hPhysicalCollideSet);
                    break;

                case C_ucTypeZdr:
                    hGeoObj = PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hPhysicalCollideSet);
                    break;

                case C_ucTypeZdm:
                    hGeoObj = PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(hPhysicalCollideSet);
                    break;

                default:
                    hGeoObj = NULL;
                    break;
                }
                if ( hGeoObj && fn_hIsTypeExistsInGeoObj(hGeoObj, _xMask) && ( (bFoundOne = fn_vGetZoneCenter(hGeoObj, _p_stReturnVector)) != 0) )
                {
                    POS_tdstCompletePosition stGlobToPerso;

                    POS_fn_vMulMatrixVertex(_p_stReturnVector,HIE_fn_hGetSuperObjectGlobalMatrix(hModule),_p_stReturnVector);
                    if ( !_bInGlobalCoordinates )
                    {
                        POS_fn_vInvertMatrix(&stGlobToPerso,HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter));
                        POS_fn_vMulMatrixVertex(_p_stReturnVector,&stGlobToPerso,_p_stReturnVector);
                    }

                    break;
                }
            }
            hChannel = hChannel->p_stNextActiveChannel;
        }
    }
}

/* 0x00476880 */
ACP_tdxBool __cdecl fn_vGetZoneCenter(ACP_tdxHandleOfObject _hGeoObj, MTH3D_tdstVector *_hZoneCenter)
{
    ACP_tdxBool bZoneIsValid;

    switch ( *_hGeoObj->d_xListOfElementsTypes )
    {

    case GEO_C_xElementSpheres:
        {
            ACP_tdxIndex xCenter;

            xCenter = GEO_xGetCenterPointOfIndexedSphere(_hGeoObj, 0, 0);
            GEO_vGetPointOfObject(_hGeoObj, _hZoneCenter, xCenter);
            bZoneIsValid = 1;
        }
        break;

    case GEO_C_xElementAlignedBoxes:
        {
            ACP_tdxIndex xMin, xMax;
            MTH3D_tdstVector stMin, stMax;

            GEO_vGetMinMaxPointOfIndexedAlignedBox(_hGeoObj, 0, 0, &xMin, &xMax);
            GEO_vGetPointOfObject(_hGeoObj, &stMin, xMin);
            GEO_vGetPointOfObject(_hGeoObj, &stMax, xMax);

            MTH3D_M_vAddVector(_hZoneCenter, &stMin, &stMax);
            MTH3D_M_vMulScalarVector(_hZoneCenter, MTH_C_Inv2, _hZoneCenter);
            bZoneIsValid = 1;
        }
        break;

    default:
        bZoneIsValid = 0;
        break;
    }
    return bZoneIsValid;
}

/* 0x00476960 */
tdstNodeInterpret *__cdecl fn_p_stCode4PersoLePlusProche(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam    stParam;
    HIE_tdxHandleToSuperObject						hCurrentSectorPerso,hGraphicSectorSO, hCloserSO = NULL;

    SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicElement;

    MTH3D_tdstVector								stMyVector ;
    struct POS_stCompletePosition					stGlobToPerso;
    MTH_tdxReal										 xBestDist = MTH_C_InfinitPlus;
    unsigned long         ulCustomBitValue;
    MTH_tdxReal										xXWeight = MTH_C_ZERO, x2DWeight = MTH_C_ZERO, x3DWeight = MTH_C_ZERO;
    float                 xPrevWeight = AI_FR2_xInfinitMinus;
    MTH3D_tdstVector     *p_stActorSighting, stDirection;
    MTH3D_tdstVector     *p_stTmpVector1, *p_stTmpVector2;
    GMT_tdxMask										xMask = (GMT_tdxMask) 0;

    MTH_tdxReal										xCosXoY = MTH_M_xConstFloatToReal(0.8944f), xSinYoZ = MTH_M_xConstFloatToReal(0.4473f);

    tdeFuncId eFuncId=M_eFuncIdInterpret(p_stTree-1);

    int i ;

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;

    fn_vGetUltraOperatorPerso(
        fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);

    M_EvalNextParameter(&stParam);

    ulCustomBitValue = M_ReturnParam_lValue(&stParam);

    /* FIX(BUGS.md#23) */
    /* as the original engine structure: PersoLePlusProche passed it unset */
    p_stActorSighting = NULL;

    /* 0x00476960 */
    switch (eFuncId)
    {
    case eFunc_CibleLaPlusProcheAvecAngles:
    case eFunc_CibleLaPlusProche:

        M_EvalNextParameter(&stParam);
        xXWeight = M_ReturnParam_xValue(&stParam);

        SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(xXWeight, MTH_C_ZERO), "Les poids doivent etre positifs ou nuls!");

        M_EvalNextParameter( &stParam );
        x2DWeight = M_ReturnParam_xValue(&stParam);
        SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(x2DWeight, MTH_C_ZERO), "Les poids doivent etre positifs ou nuls!");

        M_EvalNextParameter( &stParam );
        x3DWeight = M_ReturnParam_xValue(&stParam);
        SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(x3DWeight, MTH_C_ZERO), "Les poids doivent etre positifs ou nuls!");

        M_EvalNextParameter(&stParam);
        stDirection = M_GetSetParam_stVectorValue(&stParam);
        xMask = (GMT_tdxMask) 0x0001;

        if (eFunc_CibleLaPlusProcheAvecAngles == eFuncId)
        {
            M_EvalNextParameter( &stParam );
            xCosXoY = M_ReturnParam_xValue(&stParam);
            SAF_M_AssertWithMsg(
                MTH_M_bGreaterZero(xCosXoY) && MTH_M_bLessEqual(xCosXoY, MTH_M_xConstFloatToReal(180.0f)),
                "L'angle horizontal doit etre compris entre 0deg exclus et 180deg inclus !"
            );
            xCosXoY = MTH_M_xCos(MTH_M_xDegToRad(xCosXoY));

            M_EvalNextParameter( &stParam );
            xSinYoZ = M_ReturnParam_xValue(&stParam);
            SAF_M_AssertWithMsg(
                MTH_M_bGreaterZero(xSinYoZ) && MTH_M_bLessEqual(xSinYoZ, MTH_M_xConstFloatToReal(90.0f)),
                "L'angle vertical doit etre compris entre 0deg exclus et 90deg inclus !"
            );
            xSinYoZ = MTH_M_xSin(MTH_M_xDegToRad(xSinYoZ));
        }

    case eFunc_PersoLePlusProche:
    case eFunc_NearerActorInFieldOfVision:
        {

            hCurrentSectorPerso = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hNewSuperObjPerso,SectInfo));

            if (eFuncId == eFunc_PersoLePlusProche)
            {

                POS_fn_vGetTranslationVector( HIE_fn_hGetSuperObjectGlobalMatrix( hNewSuperObjPerso), &stMyVector );
            }

            else if (eFuncId == eFunc_NearerActorInFieldOfVision)
            {
                POS_tdxHandleToPosition hActorMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);
                POS_fn_vGetTranslationVector( hActorMatrix, &stMyVector );
                POS_fn_vGetRotationVector ( hActorMatrix, &p_stTmpVector1, &p_stActorSighting, &p_stTmpVector2 );
            }

            else
            {
                MTH3D_tdstVector vI,vJ,vK;
                struct POS_stCompletePosition stGlobPerso;

                POS_fn_vCopyMatrix(&stGlobPerso, HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso));

                if (!MTH3D_M_bIsNullVector(&stDirection)) {
                    POS_fn_vGetRotationMatrix(&stGlobPerso,&vI,&vJ,&vK);

                    MTH3D_M_vNegVector(&stDirection, &stDirection);
                    MTH3D_M_vNormalizeVector(&vJ, &stDirection);

                    if (MTH_M_bEqualWithEpsilon(MTH3D_M_xDotProductVector(&vJ, &vK), MTH_C_ONE, AI_FR2_dColinearEps)) {

                        MTH3D_M_vCrossProductVectorWithoutBuffer(&vK, &vI, &vJ);

                        MTH3D_M_vCrossProductVectorWithoutBuffer(&vI, &vJ, &vK);
                    }

                    else {

                        MTH3D_M_vCrossProductVectorWithoutBuffer(&vI, &vJ, &vK);

                        MTH3D_M_vCrossProductVectorWithoutBuffer(&vK, &vI, &vJ);
                    }

                    POS_fn_vSetRotationMatrix(&stGlobPerso,&vI,&vJ,&vK);
                }

                POS_fn_vInvertIsoMatrix(&stGlobToPerso,&stGlobPerso);
            }

            hCloserSO = fn_hGetClosestPersoInSector(
                hCloserSO, &xBestDist, &xPrevWeight, hNewSuperObjPerso, &stMyVector,
                p_stActorSighting, &stGlobToPerso, hCurrentSectorPerso, ulCustomBitValue,
                xXWeight, x2DWeight, x3DWeight, xMask, xCosXoY, xSinYoZ, eFuncId);

            SECT_M_ForEachGraphicNodeInGraphicInteractionList(hCurrentSectorPerso, hGraphicElement, i)
            {
                hGraphicSectorSO = SECT_GetSectorInGraphicList( hGraphicElement );

                hCloserSO = fn_hGetClosestPersoInSector(
                    hCloserSO, &xBestDist, &xPrevWeight, hNewSuperObjPerso, &stMyVector,
                    p_stActorSighting, &stGlobToPerso, hGraphicSectorSO, ulCustomBitValue,
                    xXWeight, x2DWeight, x3DWeight, xMask, xCosXoY, xSinYoZ, eFuncId);
            }
        }

        M_Full_GetSetParam_Perso(p_stValue, hCloserSO);
        return(p_stTree);
    break;

    default:
        break;
    }

    M_AIFatalError(E_uwAIFatalNotValidFunction);
    return p_stTree;
}

/* 0x00476F20 */
tdstNodeInterpret *__cdecl fn_p_stGraphFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
  WP_tdHandleOfGraph hGraph ;
  long lValue;
  long lWeight;
  unsigned long ulNewCaps;

  WP_tdhWayPoint hWayPoint1, hWayPoint2 ;

  M_EvalNextParameter( p_stValue );
  hGraph = M_GetSetParam_GraphValue(p_stValue) ;
  M_EvalNextParameter( p_stValue );
  hWayPoint1 = M_GetSetParam_WayPointValue(p_stValue) ;
  M_EvalNextParameter( p_stValue );
  hWayPoint2 = M_GetSetParam_WayPointValue(p_stValue) ;

  if (hGraph == NULL)
  {
	if (eFuncId == eFunc_ReseauLitCapaciteLiaisonDansGraph)
	{
	  M_Full_GetSetParam_Caps(p_stValue, (unsigned long)0);
	}
	else
	{
	  M_Full_GetSetParam_Integer(p_stValue, -1);
	}
	return(p_stTree);
  }

  switch(eFuncId)
  {
	case eFunc_ReseauLitCapaciteLiaisonDansGraph :
	{
	  if(WPG_fn_lGetLinkCapabilities (hGraph, hWayPoint1, hWayPoint2, &ulNewCaps ) == -1) {
		M_Full_GetSetParam_Caps(p_stValue, (unsigned long)0);
	  } else {
		M_Full_GetSetParam_Caps(p_stValue, ulNewCaps);
	  }
	  return(p_stTree);
	  break;
	}

	case eFunc_ReseauChangeCapaciteLiaisonDansGraph :
	{
	  M_EvalNextParameter( p_stValue );
	  ulNewCaps = M_GetSetParam_CapsValue( p_stValue);
	  M_EvalNextParameter( p_stValue );
	  lValue = M_GetSetParam_lValue(p_stValue) ;

	  lValue = WPG_fn_lChangeLinkCapabilities (hGraph, hWayPoint1, hWayPoint2, ulNewCaps, lValue ) ;

	  M_Full_GetSetParam_Integer(p_stValue, lValue);
	  return(p_stTree);
	  break;
	}

	case eFunc_ReseauLitPoidsLiaisonDansGraph :
	{
	  if(WPG_fn_lGetLinkWeight(hGraph, hWayPoint1, hWayPoint2, &lWeight ) == -1) {
		M_Full_GetSetParam_Integer(p_stValue, -1);
	  } else {
		M_Full_GetSetParam_Integer(p_stValue, lWeight);
	  }
	  return(p_stTree);
	  break;
	}

	case eFunc_ReseauChangePoidsLiaisonDansGraph :
	{
	  M_EvalNextParameter( p_stValue );
	  lWeight = M_GetSetParam_lValue(p_stValue) ;

	  lValue = WPG_fn_lChangeLinkWeight(hGraph, hWayPoint1, hWayPoint2, lWeight) ;

	  M_Full_GetSetParam_Integer(p_stValue, lValue);
	  return(p_stTree);
	  break;
	}

		default:
break;
  }

  M_AIFatalError(E_uwAIFatalNotValidFunction);

  return(p_stTree);
}

/* 0x004770F0 */
tdstNodeInterpret *__cdecl fn_p_stGraphToWayFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId;
  MS_tdxHandleToMSWay h_MSWay;
  WP_tdHandleOfGraph hGraph ;
  long lValue ;
  struct tdstEngineObject_ * hEngineObj;
  char bIsCircular;
  WP_tdHandleOfGraph hPath ;
  WP_tdhWayPoint hWayPoint1, hWayPoint2 ;
  WP_tdhGraphNode hCurrentNode ;
  unsigned long ulPersoCapability ;
  int i;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;

  eFuncId=M_eFuncIdInterpret(p_stTree-1);
  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  h_MSWay = M_GetMSHandle(hNewSuperObjPerso, MSWay);
 SAF_M_AssertWithMsg((h_MSWay != NULL),"MsWay non allou")

  M_EvalNextParameter( p_stValue );
  hGraph = M_GetSetParam_GraphValue(p_stValue) ;

  lValue = 0;

  bIsCircular=0;

  switch(eFuncId)
  {
	case eFunc_ReseauCheminLePlusCourt :
	  {

		M_EvalNextParameter( p_stValue );
		hWayPoint1 = M_GetSetParam_WayPointValue(p_stValue) ;
		M_EvalNextParameter( p_stValue );
		hWayPoint2 = M_GetSetParam_WayPointValue(p_stValue) ;

		if ( ( h_MSWay == NULL) || (hGraph == NULL) )
		{
		  M_Full_GetSetParam_Integer(p_stValue, 0L);
		  return(p_stTree);
		  break;
		}

		hEngineObj = M_GetEngineObject(hNewSuperObjPerso);
		ulPersoCapability = fn_ulGetCapabilities(hEngineObj);

		hPath = WPG_fn_lShortestPath (hGraph, hWayPoint1, hWayPoint2, ulPersoCapability ) ;

		if ( hPath ) {
		  MSWay_fn_vSetPath(h_MSWay, hPath, 0);
		  lValue = WPG_fn_lNumberOfWaypointOfGraph (hPath) ;
		}
		else {
		  MSWay_fn_vDesinitPath(h_MSWay) ;
		  lValue = 0 ;
		}

		M_Full_GetSetParam_Integer(p_stValue, lValue );
		return(p_stTree);
		break;
	  }

	case eFunc_NetworkBuildOrderedPathCircular:
	  bIsCircular = 1;
	case eFunc_NetworkBuildOrderedPath :
	  {

		M_EvalNextParameter( p_stValue );
		hWayPoint1 = M_GetSetParam_WayPointValue(p_stValue);

		if ( ( h_MSWay == NULL) || (hGraph == NULL) )
		{
		  M_Full_GetSetParam_Integer(p_stValue, 0L);
		  return(p_stTree);
		  break;
		}

		hPath = WPG_fn_lBuildOrderedPath(hGraph, hWayPoint1 );

		if ( hPath ) {
		  MSWay_fn_vSetPath(h_MSWay, hPath, bIsCircular);
		  lValue = WPG_fn_lNumberOfWaypointOfGraph (hPath);
		}
		else {
		  MSWay_fn_vDesinitPath(h_MSWay) ;
		  lValue = 0 ;
		}

		M_Full_GetSetParam_Integer(p_stValue, lValue );
		return(p_stTree);
		break;
	  }

	case eFunc_NetworkAllocateGraphToMSWayCircular:
	  bIsCircular = 1;
	case eFunc_NetworkAllocateGraphToMSWay:
	  {

		if ( ( h_MSWay == NULL) || (hGraph == NULL) )
		{
		  M_Full_GetSetParam_Integer(p_stValue, 0);
		  return(p_stTree);
		  break;
		}

		LST2_M_DynamicGetElementNumber(&hGraph->m_hListOfNode, hCurrentNode, 0, i);

		hPath = WPG_fn_lBuildOrderedPath(hGraph, hCurrentNode->m_hWayPoint );

		if ( hPath ) {
		  MSWay_fn_vSetPath(h_MSWay, hPath, bIsCircular);
		  lValue = WPG_fn_lNumberOfWaypointOfGraph (hPath);
		}
		else {
		  MSWay_fn_vDesinitPath(h_MSWay) ;
		  lValue = 0 ;
		}

		M_Full_GetSetParam_Integer(p_stValue, lValue );
		return(p_stTree);
		break;
	  }

	default:
		break;
  }

  M_AIFatalError(E_uwAIFatalNotValidFunction);

  return(p_stTree);
}

/* 0x00477300 */
tdstNodeInterpret *__cdecl fn_p_stWayFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
  MS_tdxHandleToMSWay h_MSWay;
  long lValue, lIndex;
  long lWeight;
  unsigned long ulNewCaps;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  h_MSWay = M_GetMSHandle(hNewSuperObjPerso, MSWay);

  SAF_M_AssertWithMsg((h_MSWay != NULL),"MsWay non allou")
   if ( h_MSWay == NULL) {
    switch(eFuncId)
    {
      case eFunc_ReseauLitWPAIndex :
        M_Full_GetSetParam_WayPoint(p_stValue, NULL );
        break;
      case eFunc_ReseauLitCapaciteLiaisonAIndex :
        M_Full_GetSetParam_Caps(p_stValue, (unsigned long)0);
			default : break;
    }
    M_Full_GetSetParam_Integer(p_stValue, -1 );
    return(p_stTree);
  }

  switch(eFuncId)
  {
  case eFunc_ReseauLitIndexCourant:
    {

      lValue = MSWay_fn_lGetCurrentIndexInPath (h_MSWay) ;

      M_Full_GetSetParam_Integer(p_stValue, lValue );
      return(p_stTree);
	  break;

    }

  case eFunc_ReseauForceIndexCourant:
    {
      M_EvalNextParameter( p_stValue );
      lValue = MSWay_fn_lSetCurrentIndexInPath(h_MSWay, M_GetSetParam_lValue(p_stValue) );

      M_Full_GetSetParam_Integer(p_stValue, lValue );
      return(p_stTree);
	  break;
    }

  case eFunc_ReseauLitPremierIndex:
    {
      lValue = MSWay_fn_lGetFirstIndexInPath ( h_MSWay ) ;

      M_Full_GetSetParam_Integer(p_stValue, lValue );
      return(p_stTree);
	  break;
    }

  case eFunc_ReseauLitDernierIndex:
    {
      lValue = MSWay_fn_lGetLastIndexInPath ( h_MSWay ) ;

      M_Full_GetSetParam_Integer(p_stValue, lValue );
      return(p_stTree);
	  break;
    }
		case eFunc_ReseauIncrementIndex :
      {

        M_EvalNextParameter( p_stValue );
        lValue=MSWay_fn_lIncrementCurrentIndexInPath(h_MSWay, M_GetSetParam_lValue(p_stValue) );

        M_Full_GetSetParam_Integer(p_stValue, lValue );
        return(p_stTree);
		break;
      }
    case eFunc_ReseauDecrementIndex :
      {

        M_EvalNextParameter( p_stValue );
        lValue=MSWay_fn_lIncrementCurrentIndexInPath(h_MSWay, -(M_GetSetParam_lValue(p_stValue)) );

        M_Full_GetSetParam_Integer(p_stValue, lValue );
        return(p_stTree);
		break;
      }
    case eFunc_ReseauLitWPAIndex :
      {
        WP_tdhWayPoint hWayPoint ;

        M_EvalNextParameter( p_stValue );
        hWayPoint=MSWay_fn_hGetWayPointOfPath(h_MSWay, M_GetSetParam_lValue(p_stValue) );

        M_Full_GetSetParam_WayPoint(p_stValue, hWayPoint );
        return(p_stTree);
		break;
      }
    case eFunc_ReseauLitCapaciteLiaisonAIndex :
      {

        M_EvalNextParameter( p_stValue );
        lIndex = M_GetSetParam_lValue(p_stValue) ;

        ulNewCaps = MSWay_fn_ulGetCapsForNextWayPointOfPath (h_MSWay, lIndex) ;

        M_Full_GetSetParam_Caps(p_stValue, ulNewCaps);
        return(p_stTree);
		break;
      }

    case eFunc_ReseauChangeCapaciteLiaisonAIndex :
      {

        M_EvalNextParameter( p_stValue );
        lIndex = M_GetSetParam_lValue(p_stValue) ;
        M_EvalNextParameter( p_stValue );
        ulNewCaps = M_GetSetParam_CapsValue( p_stValue);
        M_EvalNextParameter( p_stValue );
        lValue = M_GetSetParam_lValue(p_stValue) ;

        lValue = MSWay_fn_lChangeCapsForNextWayPointOfPath (h_MSWay, lIndex, ulNewCaps, lValue) ;

        M_Full_GetSetParam_Integer(p_stValue, lValue);
        return(p_stTree);
		break;
      }
    case eFunc_ReseauLitPoidsLiaisonAIndex :
      {

        M_EvalNextParameter( p_stValue );
        lIndex = M_GetSetParam_lValue(p_stValue) ;

        lWeight = MSWay_fn_lGetWeightForNextWayPointOfPath (h_MSWay, lIndex) ;

        M_Full_GetSetParam_Integer(p_stValue, lWeight);
        return(p_stTree);
		break;
      }
    case eFunc_ReseauChangePoidsLiaisonAIndex :
      {

        M_EvalNextParameter( p_stValue );
        lIndex = M_GetSetParam_lValue(p_stValue) ;
        M_EvalNextParameter( p_stValue );
        lWeight = M_GetSetParam_lValue(p_stValue) ;

        lValue = MSWay_fn_lChangeWeightForNextWayPointOfPath (h_MSWay, lIndex, lWeight) ;

        M_Full_GetSetParam_Integer(p_stValue, lValue);
        return(p_stTree);
		break;
      }

    case eFunc_NetworkGetIndexOfWPInMSWay:
      {

        WP_tdhWayPoint hWayPoint;
        M_EvalNextParameter( p_stValue );
        hWayPoint = M_GetSetParam_WayPointValue(p_stValue);

        lValue = MSWay_fn_lLookForWPInMSWay(h_MSWay, hWayPoint);

        M_Full_GetSetParam_Integer(p_stValue, lValue );
        return(p_stTree);
		break;
      }

    case eFunc_NetworkForceWPToCurrent:
      {
        long lIndex;

        WP_tdhWayPoint hWayPoint;
        M_EvalNextParameter( p_stValue );
        hWayPoint = M_GetSetParam_WayPointValue(p_stValue) ;

        lIndex = MSWay_fn_lLookForWPInMSWay(h_MSWay, hWayPoint);
        if (lIndex != -1)
          lValue = MSWay_fn_lSetCurrentIndexInPath(h_MSWay, lIndex );
        else
          lValue = -1;

        M_Full_GetSetParam_Integer(p_stValue, lValue );
        return(p_stTree);
		break;
      }

	default:
		break;
  }

  M_AIFatalError(E_uwAIFatalNotValidFunction);
    return(p_stTree);
}

/* 0x00477630 */
tdstNodeInterpret *__cdecl fn_p_stCloserWPInGraph(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_            eFuncId = M_eFuncIdInterpret(p_stTree-1);
	long                       lValue, lIndex, lNbWPInGraph, lTypeOfWPToTest = 0, lTypeOfWP;
	WP_tdHandleOfGraph         hGraph;
	WP_tdhWayPoint		         hBestWP = (WP_tdhWayPoint)NULL;
	WP_tdhWayPoint		         hWayPoint = NULL, hWayPoint1 = NULL, hWayPoint2 = NULL;
	MTH_tdxReal			           xBestDist = MTH_C_MinusONE;
	MTH_tdxReal                xTmp;
	MTH3D_tdstVector	         stCurrentWPVector, stPosPerso, stTempVector;
	HIE_tdxHandleToSuperObject hCurrentSectorPerso;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(p_stValue);
	hGraph = M_GetSetParam_GraphValue(p_stValue) ;

	M_EvalNextParameter( p_stValue );
	lValue = M_GetSetParam_lValue(p_stValue) ;

	switch(eFuncId)
	{
	case eFunc_NetworkCloserWPOfType:
		M_EvalNextParameter( p_stValue );
		lTypeOfWPToTest = (long)M_GetSetParam_CapsValue(p_stValue);

		M_EvalNextParameter( p_stValue );
		hWayPoint1 = M_GetSetParam_WayPointValue(p_stValue) ;
		M_EvalNextParameter( p_stValue );
		hWayPoint2 = M_GetSetParam_WayPointValue(p_stValue) ;

	case eFunc_ReseauWPLePlusProche:
		{

			if (hGraph == NULL)
			{
				M_Full_GetSetParam_WayPoint(p_stValue, (WP_tdhWayPoint)NULL);
				return(p_stTree);
				break;
			}

			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),&stPosPerso);

			hCurrentSectorPerso = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hNewSuperObjPerso, SectInfo));

			lNbWPInGraph = WPG_fn_lNumberOfWaypointOfGraph (hGraph) ;

			for ( lIndex = 0; lIndex < lNbWPInGraph; lIndex ++ )
			{
				hWayPoint = WPG_fn_hGetWaypointOfGraph(hGraph, lIndex, &lTypeOfWP);
				if
					(
					(eFuncId != eFunc_NetworkCloserWPOfType)
					||
					(
					(hWayPoint != hWayPoint1)
					&& (hWayPoint != hWayPoint2)
					&& ((lTypeOfWPToTest & lTypeOfWP) == lTypeOfWPToTest)
					)
					)
				{

					WP_fnv_WayPoint_ComputeLocation( hWayPoint, &stCurrentWPVector);
					MTH3D_M_vSubVector(&stTempVector, &stCurrentWPVector, &stPosPerso);
					xTmp = MTH3D_M_xNormVector(&stTempVector);

					if
						(
						(MTH_M_bEqual(xBestDist, MTH_C_MinusONE))
						||
						(MTH_M_bLess(xTmp, xBestDist))
						)
					{
						if ( lValue )
						{

							if
								(
								!HIE_bDetectIntersectSegmentWithSuperObject(
								&stPosPerso,

								&stTempVector,
								hCurrentSectorPerso
								)
								)
							{
								xBestDist = MTH3D_M_xNormVector(&stTempVector);
								hBestWP = hWayPoint;
							}
						}
						else
						{
							xBestDist = MTH3D_M_xNormVector(&stTempVector);
							hBestWP = hWayPoint;
						}
					}
				}
			}
			M_Full_GetSetParam_WayPoint(p_stValue, hBestWP);
			return(p_stTree);
		}
		break;

	case eFunc_ReseauWPLePlusDansLAxe2:
		M_EvalNextParameter( p_stValue );
		lTypeOfWPToTest = (long)M_GetSetParam_CapsValue(p_stValue);

		M_EvalNextParameter( p_stValue );
		hWayPoint1 = M_GetSetParam_WayPointValue(p_stValue) ;
		M_EvalNextParameter( p_stValue );
		hWayPoint2 = M_GetSetParam_WayPointValue(p_stValue) ;

	case eFunc_ReseauWPLePlusDansLAxe:
		{

			MTH3D_tdstVector stAxisVector,
				stPersoWaypointVector;

			tdstGetSetParam  stParam;

			M_EvalNextParameter(&stParam);
			stAxisVector = M_GetSetParam_stVectorValue(&stParam);

			if (hGraph == NULL)
			{
				M_Full_GetSetParam_WayPoint(p_stValue, (WP_tdhWayPoint)NULL);
				return(p_stTree);
				break;
			}

			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),&stPosPerso);

			hCurrentSectorPerso = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hNewSuperObjPerso, SectInfo));

			lNbWPInGraph = WPG_fn_lNumberOfWaypointOfGraph (hGraph) ;
			hBestWP	   = NULL;

			for ( lIndex = 0; lIndex < lNbWPInGraph; lIndex ++ )
			{
				hWayPoint = WPG_fn_hGetWaypointOfGraph(hGraph, lIndex, &lTypeOfWP);

				if (
					(eFuncId != eFunc_ReseauWPLePlusDansLAxe2) ||
					( (hWayPoint != hWayPoint1)	&& (hWayPoint != hWayPoint2) &&
					((lTypeOfWPToTest & lTypeOfWP) == lTypeOfWPToTest) )
					)
				{

					WP_fnv_WayPoint_ComputeLocation( hWayPoint, &stCurrentWPVector);

					MTH3D_M_vSubVector( &stPersoWaypointVector, &stCurrentWPVector, &stPosPerso );

					xTmp = MTH3D_M_xDotProductVector(&stAxisVector, &stPersoWaypointVector )/MTH3D_M_xNormVector(&stPersoWaypointVector );

					if ( (MTH_M_bEqual(xBestDist, MTH_C_MinusONE)) || (MTH_M_bGreater(xTmp, xBestDist)) )
					{
						if (lValue)
						{

							if (
								!HIE_bDetectIntersectSegmentWithSuperObject( &stPosPerso,

								&stPersoWaypointVector,
								hCurrentSectorPerso )
								)
							{
								xBestDist = xTmp;
								hBestWP   = hWayPoint;
							}
						}
						else
						{
							xBestDist = xTmp;
							hBestWP   = hWayPoint;
						}
					}
				}
			}

			M_Full_GetSetParam_WayPoint(p_stValue, hBestWP);
			return(p_stTree);
		}
		break;

	default:
		break;
  }

  M_AIFatalError(E_uwAIFatalNotValidFunction);

  return(p_stTree);
}

/* 0x00477A80 */
tdstNodeInterpret *__cdecl fn_p_stTravelOnAGraph(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_		         eFuncId = M_eFuncIdInterpret(p_stTree-1);
	long                       lIndex, lTypeOfWP;
	unsigned long ulCapaToTest;
	WP_tdHandleOfGraph         hGraph;
	WP_tdhWayPoint		         hWayPoint, hWayPoint2;
	WP_tdhGraphNode				hCurrentNode;
	WP_tdHandleOfListOfArc		hListOfArc = NULL;
	long lValue = 0;

	M_EvalNextParameter(p_stValue);
	hGraph = M_GetSetParam_GraphValue(p_stValue) ;

	lTypeOfWP = 0L;
	if ( (eFuncId == eFunc_NetworkAffectTypeOfConnectedWP) || (eFuncId == eFunc_NetworkAffectTypeOfConnectedWPWithCapa) ) {

		M_EvalNextParameter( p_stValue );
		lTypeOfWP = (long)M_GetSetParam_CapsValue(p_stValue);
	}

	M_EvalNextParameter( p_stValue );
	hWayPoint = M_GetSetParam_WayPointValue(p_stValue) ;

	ulCapaToTest = (unsigned long)0;

	if(
			(eFuncId == eFunc_NetworkNextWPWithCapa)

			||
			(eFuncId == eFunc_NetworkAffectTypeOfConnectedWPWithCapa)

		)
	{

		M_EvalNextParameter( p_stValue );
		ulCapaToTest = (unsigned long)M_GetSetParam_CapsValue(p_stValue);
	}

	if ( (eFuncId == eFunc_NetworkAffectTypeOfConnectedWP) || (eFuncId == eFunc_NetworkAffectTypeOfConnectedWPWithCapa) ) {
		M_EvalNextParameter(p_stValue);
		lValue = (unsigned char) M_GetSetParam_lValue(p_stValue);
	}

	lIndex = -1;
	hWayPoint2 = (WP_tdhWayPoint)NULL;

	LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex) {
		if ( hCurrentNode->m_hWayPoint == hWayPoint ) {
			hWayPoint2 = hWayPoint;
			break ;
		}
	}

	if ( hWayPoint2 ) {
		hListOfArc = WPG_fn_hGetArcList(hCurrentNode);
	}

	switch(eFuncId)
	{
	case eFunc_NetworkNextWPWithCapa:
		{
			hWayPoint2 = (WP_tdhWayPoint) NULL;
			if ( hListOfArc ) {

				/* the 4-byte maximum (long has 8 bytes on x86_64 Linux: the cast below is negative there) */
				long lBestWeight = 0x7fffffffL;
				WP_tdHandleOfArc hElement;
				LST2_M_DynamicForEachElementOf(&hListOfArc->m_hArc, hElement, lIndex) {

					hWayPoint = hElement->m_hNode->m_hWayPoint;

					if ( (hElement->m_ulCapability & ulCapaToTest) && (hElement->m_lWeight < lBestWeight) ) {
						lBestWeight = hElement->m_lWeight;
						hWayPoint2 = hWayPoint;
					}
				}
			}
			M_Full_GetSetParam_WayPoint(p_stValue, hWayPoint2);
		}
		break;

	case eFunc_NetworkAffectTypeOfConnectedWP:
	case eFunc_NetworkAffectTypeOfConnectedWPWithCapa:
		{
			long lNbOfConnectedWP = 0;

			if (lValue == 2)
			{
				LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex) {
					hCurrentNode->m_lTypeOfWP &= ~lTypeOfWP;
				}
			}
			if (lValue == 3)
			{
				LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex) {
					hCurrentNode->m_lTypeOfWP = 0;
				}
			}

			if ( hListOfArc ) {

				WP_tdHandleOfArc hElement;
				LST2_M_DynamicForEachElementOf(&hListOfArc->m_hArc, hElement, lIndex) {

					if ( (eFuncId != eFunc_NetworkAffectTypeOfConnectedWPWithCapa)
						|| (hElement->m_ulCapability & ulCapaToTest) ) {
						lNbOfConnectedWP++;

						switch (lValue)
						{
						case 0:
						case 2:
							hElement->m_hNode->m_lTypeOfWP |= lTypeOfWP;
							break;
						case 1:
						case 3:
							hElement->m_hNode->m_lTypeOfWP = lTypeOfWP;
							break;
						case 4:
							hElement->m_hNode->m_lTypeOfWP &= ~lTypeOfWP;;
							break;
						case 5:
							hElement->m_hNode->m_lTypeOfWP = 0;
							break;
						}

					}
				}
			}
			M_Full_GetSetParam_Integer(p_stValue, lNbOfConnectedWP );

		}
		break;

	default:

		M_AIFatalError(E_uwAIFatalNotValidFunction);
		break;
	}

	return(p_stTree);
}

/* 0x00477CC0 */
tdstNodeInterpret *__cdecl fn_p_stMiscFuncOnTypeOfWP(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long                       lTypeOfWP, lIndex;
	WP_tdHandleOfGraph         hGraph;
	WP_tdhWayPoint		         hWayPoint;
	WP_tdhGraphNode            hCurrentNode, hTheNode;

	M_EvalNextParameter(p_stValue);
  hGraph = M_GetSetParam_GraphValue(p_stValue) ;

	M_EvalNextParameter( p_stValue );
	hWayPoint = M_GetSetParam_WayPointValue(p_stValue) ;

	lIndex = -1;
	hTheNode = (WP_tdhGraphNode)NULL;

	LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex) {
		if ( hCurrentNode->m_hWayPoint == hWayPoint ) {
	  hTheNode = hCurrentNode;
			break ;
		}
	}

  lTypeOfWP = 0L;

	if ( hTheNode )
		lTypeOfWP = hTheNode->m_lTypeOfWP;

  M_Full_GetSetParam_Caps(p_stValue, lTypeOfWP);

	return(p_stTree);
}

/* 0x00477D20 */
tdstNodeInterpret *__cdecl fn_p_stGetSituationOnRail(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_				eFuncId=M_eFuncIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject	hNewPerso;
    tdstGetSetParam			stParam;
	MTH_tdxReal					xDist;
	MS_tdxHandleToMSWay			h_MSWay;
	long						lCurrentIndex;
	long						lNbWp;
	WP_tdhWayPoint				hWayPoint;
	long						lValue=0;
	MTH3D_tdstVector			stWpPosition;
	MTH3D_tdstVector			stPersoPosition;

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewPerso);

	M_EvalNextParameter(&stParam);
	xDist = M_GetSetParam_xValue(&stParam);

	h_MSWay = M_GetMSHandle(hNewPerso, MSWay);
	if ( h_MSWay == NULL)
	{
		M_Full_GetSetParam_Integer(p_stValue, -1 );
	    return (p_stTree);
	}

	lNbWp = MSWay_fn_lGetNumberWayPointInPath(h_MSWay);

	lCurrentIndex = MSWay_fn_lGetCurrentIndexInPath(h_MSWay);

	if (lCurrentIndex == 1)
	{
		lValue = 1;

		hWayPoint = MSWay_fn_hGetWayPointOfPath (h_MSWay,0);
	}
	else
	{
		if (lCurrentIndex == (lNbWp -1))
		{
			lValue = 2;

			hWayPoint = MSWay_fn_hGetWayPointOfPath (h_MSWay,lCurrentIndex);
		}
		else
		{
			M_Full_GetSetParam_Integer(p_stValue, 0 );
		    return (p_stTree);
		}

	}

	if (MTH_M_bEqualZero(xDist))
		xDist = WP_fnx_WayPoint_GetRadius(hWayPoint);

 	POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectMatrix(hNewPerso), &stPersoPosition);

	WP_fnv_WayPoint_GetVertex(hWayPoint, &stWpPosition);

	if (
		(!MTH3D_M_bEqualVector(&stWpPosition, &stPersoPosition))
		&&
		MTH_M_bLess(MTH3D_M_xVectorGap(&stWpPosition, &stPersoPosition), xDist)
	   )
	{
		M_Full_GetSetParam_Integer(p_stValue, lValue);
	}
	else
	{
		M_Full_GetSetParam_Integer(p_stValue, 0 );
	}

	return(p_stTree);
}

/* 0x00477E90 */
tdstNodeInterpret *__cdecl fn_p_stPersoCapabilityFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
  unsigned long ubf32Capabilities = 0;

  struct tdstEngineObject_ * hEngineObj;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

  ubf32Capabilities = fn_ulGetCapabilities(hEngineObj);

  M_Full_GetSetParam_Caps(p_stValue, ubf32Capabilities);

	return(p_stTree);
}

/* 0x00477EE0 */
tdstNodeInterpret *__cdecl fn_p_stCapabilityFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    unsigned char ucBitNumber;
    unsigned long ubf32Capabilities;

    ubf32Capabilities = 0;

    M_EvalNextParameter( p_stValue );
    ucBitNumber = (unsigned char) M_GetSetParam_lValue(p_stValue);
    if (ucBitNumber >= 32)
    {
        ubf32Capabilities = 0;
    }

    /* the x86 shift counts modulo 32, the C one leaves 32 and more open */
    ubf32Capabilities = 1UL << (ucBitNumber & 31);

    M_Full_GetSetParam_Caps(p_stValue, ubf32Capabilities);

    return(p_stTree);
}

/* 0x00477F10 */
tdstNodeInterpret *__cdecl fn_p_stGetScrollSpeed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	tdstGetSetParam stParam		;

	if (eFuncId==eFunc_GetScrollSpeed)
	{
		MTH3D_tdstVector stVector;
		unsigned long ulObstacleType;

		M_EvalNextParameter(&stParam);
		ulObstacleType = M_GetSetParam_ulValue(&stParam);

		fn_vGetScrollSpeedMatCollided(p_SuperObjPerso,&stVector,ulObstacleType);

		M_Full_GetSetParam_p_stVertex(p_stValue,&stVector);
		return (p_stTree);
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x00477F90 */
tdstNodeInterpret *__cdecl fn_p_stGetNbFrame(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	if (eFuncId==eFunc_GetNbFrame) {

		M_Full_GetSetParam_Integer(p_stValue,PLA_fn_uwGetNbFrameInCurrAnim(hNewSuperObjPerso));
		return (p_stTree);
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x00478000 */
tdstNodeInterpret *__cdecl fn_p_stVectorOperations(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);
	MTH3D_tdstVector *p_stV = &M_GetSetParam_stVertexValue(p_stValue);

	M_EvalNextParameter(p_stValue);

	switch ( eFuncId )
	{

	case eFunc_CrossProduct:
		{
			MTH3D_tdstVector stV1 = *p_stV, stV2;

			M_EvalNextParameter(p_stValue);
			stV2 = M_GetSetParam_stVectorValue(p_stValue);

			MTH3D_M_vCrossProductVectorWithoutBuffer(p_stV,&stV1,&stV2);

		}
		return p_stTree;
		break;

	case eFunc_Normalize:
        if ( !(	MTH_M_bEqualWithEpsilon ( MTH3D_M_xGetXofVector(p_stV), MTH_C_ZERO, AI_FR2_xNormEpsilon /* 0x49CCD8 */ )
				&&	MTH_M_bEqualWithEpsilon ( MTH3D_M_xGetYofVector(p_stV), MTH_C_ZERO, AI_FR2_xNormEpsilon )
				&&	MTH_M_bEqualWithEpsilon ( MTH3D_M_xGetZofVector(p_stV), MTH_C_ZERO, AI_FR2_xNormEpsilon )
			  )
		   )
        {

            MTH3D_M_vNormalizeVector(p_stV, p_stV);

        }
		return (p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return p_stTree;
}

/* 0x00478180 */
tdstNodeInterpret *__cdecl fn_p_stGetSPOCoordinates(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	tdstGetSetParam stParam		;
	HIE_tdxHandleToSuperObject hSpo;

	M_EvalNextParameter(&stParam);
	hSpo=M_GetSetParam_SuperObjectValue(&stParam);

	if (eFuncId == eFunc_GetSPOCoordinates) {
		MTH3D_tdstVector stCoordinates;

		if (HIE_fn_bIsSuperObjectValid(hSpo))
			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectMatrix(hSpo),&stCoordinates);
		else
			MTH3D_M_vNullVector(&stCoordinates);

		M_Full_GetSetParam_p_stVertex(p_stValue,&stCoordinates);

		return (p_stTree);
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x00478220 */
tdstNodeInterpret *__cdecl fn_p_stGetNbActivePerso(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree - 1);

    if (eFuncId == eFunc_GetNbActivePerso)
    {
        M_Full_GetSetParam_Integer(p_stValue, GAM_fn_lGetNbPersoActive());
        return (p_stTree);
    }
    M_AIFatalError(E_uwAIFatalNotValidFunction);
    return(p_stTree);
}

/* 0x00478260 */
tdstNodeInterpret *__cdecl fn_p_stTractionFactorFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
  unsigned char ucTractionFactor = 0;

  struct tdstEngineObject_ * hEngineObj;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

  switch(eFuncId)
	{
	  case eFunc_GetTractionFactor :
      ucTractionFactor = fn_ucStandardGameGetTractionFactor(hEngineObj->h_StandardGame);
			break;

    default:
			break;
  }

  M_GetSetParam_lValue(p_stValue) = ucTractionFactor;   /* FIX(BUGS.md#46) */
  M_GetSetParam_Type(p_stValue) = E_vt_0To255;

	return(p_stTree);
}

/* 0x004782C0 */
tdstNodeInterpret *__cdecl fn_p_stGetZDxCenter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject hCharacter;
	GMT_tdxMask xMask;
	MTH3D_tdstVector *p_stCenter = &M_GetSetParam_stVertexValue(p_stValue);
	unsigned char ucZoneType;

	M_EvalNextParameter(p_stValue);
	hCharacter=M_GetSetParam_p_stSupObjValue(p_stValue);
	SAF_M_AssertWithMsg(hCharacter, "le perso specifie est invalide!");

	M_EvalNextParameter(p_stValue);
	xMask=(GMT_tdxMask) M_GetSetParam_xMaskValue(p_stValue);

	MTH3D_M_vNullVector(p_stCenter);

	switch(eFuncId)
	{
	case eFunc_GetCenterZDEType :
		ucZoneType = C_ucTypeZde;
		break;

	case eFunc_GetCenterZDMType :
		ucZoneType = C_ucTypeZdm;
		break;

	case eFunc_GetCenterZDRType :
		ucZoneType = C_ucTypeZdr;
		break;

	case eFunc_GetCenterZDDType :
		ucZoneType = C_ucTypeZdd;
		break;

	default :
		ucZoneType = 0xff;
		break;
	}

	M_GetSetParam_Type(p_stValue) = E_vt_Vector;
	fn_vInternGetZDxCenter(hCharacter, xMask, ucZoneType, FALSE, p_stCenter);

	return(p_stTree);
}

/* 0x00478380 */
HIE_tdxHandleToSuperObject fn_hGetNearestActorInSectorWithAnyCustombit(
  HIE_tdxHandleToSuperObject _hMe,
  HIE_tdxHandleToSuperObject _hSector,
  unsigned long _ulFilterCustomBits
)
{
	SECT_tdxHandleOfElementLstCharacter hCharacterElement;
	HIE_tdxHandleToSuperObject			hCharacterSO=NULL;
	HIE_tdxHandleToSuperObject			hCloserSO=NULL;
	MTH_tdxReal							xBestDist= MTH_C_InfinitPlus;
	int									i;
	MTH_tdxReal							xTmp;
	MTH3D_tdstVector					stMyPosition,stActorsPosition;

	POS_fn_vGetTranslationVector( HIE_fn_hGetSuperObjectGlobalMatrix( _hMe), &stMyPosition );

	SECT_M_ForEachCharListInSector(_hSector, hCharacterElement, i)
	{
		hCharacterSO = SECT_GetCharacterInList( hCharacterElement );

		if ( hCharacterSO != _hMe )
		{

			if ( (fn_ulStandardGameGetCustomBits(M_GetMSHandle(hCharacterSO,StandardGame)) & _ulFilterCustomBits) != 0 )
			{

				POS_fn_vGetTranslationVector( HIE_fn_hGetSuperObjectGlobalMatrix( hCharacterSO ), &stActorsPosition );

				xTmp = MTH3D_M_xVectorGapSqr(&stActorsPosition, &stMyPosition);
				if ( MTH_M_bLess(xTmp, xBestDist) )
				{
					xBestDist = xTmp;
					hCloserSO = hCharacterSO;
				}
			}
		}
	}
  return hCloserSO;
}

/* 0x00478450 */
tdstNodeInterpret *__cdecl fn_p_stGetNearestActorInCurrentSector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam								stParam;
	HIE_tdxHandleToSuperObject					hCurrentSectorPerso,hCloserSO = NULL;
	unsigned long								ulCustomBitValue;

	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);

	M_EvalNextParameter( &stParam );

	ulCustomBitValue = M_ReturnParam_lValue(&stParam);

	hCurrentSectorPerso = fn_h_SectInfoGetCurrentSector( M_GetMSHandle( hNewSuperObjPerso, SectInfo ) );

	hCloserSO = fn_hGetNearestActorInSectorWithAnyCustombit(
				hNewSuperObjPerso,
				hCurrentSectorPerso,
				ulCustomBitValue
			);

	M_Full_GetSetParam_Perso(p_stValue, hCloserSO);
	return(p_stTree);

}

/* 0x004784F0 */
tdstNodeInterpret *__cdecl fn_p_stDotProduct(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	MTH3D_tdstVector	stV1, *p_stV2;
	MTH_tdxReal			xReturnValue;

	p_stV2 = &M_GetSetParam_stVectorValue(p_stValue);

	M_EvalNextParameter(p_stValue);
	stV1 = *p_stV2;

	M_EvalNextParameter(p_stValue);

	xReturnValue = MTH3D_M_xDotProductVector (&stV1,p_stV2);

	M_Full_GetSetParam_Float(p_stValue, xReturnValue );
    return p_stTree;
}

/* 0x00478560 */
tdstNodeInterpret *__cdecl fn_p_stGetCPUCounter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	unsigned long		ulValue;

	ulValue = TMR_fn_ulFastGetInternalCounter();

	M_Full_GetSetParam_Integer(p_stValue, ulValue);
    return(p_stTree);
}

/* 0x00478580 */
tdstNodeInterpret *__cdecl fn_p_stGetDTFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

    M_Full_GetSetParam_Float(p_stValue, MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime));
    return (p_stTree);
}
/* 0x004785B0 */
tdstNodeInterpret *__cdecl fn_p_stGetNormalCollideVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	MTH3D_tdstVector stNormalVector;
	DNM_tdstReport *p_stDynamReport;
	DNM_tdstObstacle* p_stObstacle = NULL;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	MTH3D_M_vNullVector(&stNormalVector);

	SAF_M_AssertWithMsg(DNM_M_bDynamicsIsCollisionReport(fn_p_stDynamGetDynamics(M_GetMSHandle(hNewSuperObjPerso,Dynam))), "la mecanique a besoin du rapport de collisions pour cet appel");
	p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso);

	switch ( eFuncId )
	{
	case eFunc_GetNormalCollideVector2:
		{
			long lWhichObstacle;
			M_EvalNextParameter(p_stValue);
			lWhichObstacle = M_GetSetParam_lValue(p_stValue);
			switch ( lWhichObstacle )
			{
			default:
				SAF_M_AssertWithMsg(FALSE, "l'obstacle specifie n'est pas valide");
				M_Full_GetSetParam_p_stVertex(p_stValue, &stNormalVector);
				return p_stTree;
				break;

			case 0:
				p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
				break;

			case 1:
				p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
				break;

			case 2:
				p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
				break;

			case 3:
				p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
				break;

			case 4:
				p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
				break;

			case 5:
				p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
				break;
			}
			M_Full_GetSetParam_p_stVertex(p_stValue, DNM_M_p_stObstacleGetNorm(p_stObstacle));
		}
		return p_stTree;
		break;

	case eFunc_GetNormalCollideVector:
		{
			unsigned long ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);
			if ( (ulSurfState & C_WOT_ulMobile) == C_WOT_ulMobile )
			{
				p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( (ulSurfState & C_WOT_ulGround) == C_WOT_ulGround )
			{
				p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( (ulSurfState & C_WOT_ulWall) == C_WOT_ulWall )
			{
				p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( (ulSurfState & C_WOT_ulWater) == C_WOT_ulWater )
			{
				p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( (ulSurfState & C_WOT_ulCeiling) == C_WOT_ulCeiling )
			{
				p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( ulSurfState == C_WOT_ulNoObstacle )
			{
				p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
				MTH3D_M_vAddVector(&stNormalVector, &stNormalVector, DNM_M_p_stObstacleGetNorm(p_stObstacle));
			}
			if ( !MTH3D_M_bIsNullVector(&stNormalVector) )
			{
				MTH3D_M_vNormalizeVector(&stNormalVector, &stNormalVector);
			}
			M_Full_GetSetParam_p_stVertex(p_stValue,&stNormalVector);
		}
		return p_stTree;
		break;

	default:
		break;
	}
	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x004788E0 */
tdstNodeInterpret *__cdecl fn_p_stCollideCommunicationFunc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);
	short wIndex = 0;
	MS_tdxHandleToCollSet _hCollSet;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	_hCollSet = M_GetMSHandle(hNewSuperObjPerso,CollSet);

	switch ( eFuncId )
	{
	case eFunc_GetColliderType:
		if ( _hCollSet )
			wIndex = fn_ucCollSetGetColliderType(_hCollSet);
		M_Full_GetSetParam_Integer(p_stValue, wIndex);
		break;

	case eFunc_GetColliderVector:
		{

			MTH3D_tdstVector *p_stDstVect = &M_GetSetParam_stVertexValue(p_stValue);

			M_EvalNextParameter(p_stValue);
			wIndex = M_GetSetParam_wValue(p_stValue);

			SAF_M_AssertWithMsg((wIndex >= 0) && (wIndex < C_wCollsetNbCollisionVectors), "L'index du vecteur specifie n'existe pas!");
			if ( _hCollSet )
				*p_stDstVect = fn_stCollSetGetColliderVector(_hCollSet, wIndex);
			else
				MTH3D_M_vNullVector(p_stDstVect);
			M_GetSetParam_Type(p_stValue) = E_vt_Vector;
		}
		break;

	case eFunc_GetColliderReal:
		{
			M_EvalNextParameter(p_stValue);
			wIndex = M_GetSetParam_wValue(p_stValue);
			SAF_M_AssertWithMsg((wIndex >= 0) && (wIndex < C_wCollsetNbCollisionReals), "L'index du reel specifie n'existe pas!");
			M_Full_GetSetParam_Float(p_stValue, _hCollSet ? fn_xCollSetGetColliderReal(_hCollSet, wIndex) : MTH_C_ZERO );
		}
		break;
	default:
break;
	}

	return p_stTree;
}

/* 0x00478A20 */
tdstNodeInterpret *__cdecl fn_p_stGetPersoSighting(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_      eFuncId = M_eFuncIdInterpret(p_stTree - 1);
    MTH3D_tdstVector    *p_stTmpV0, *p_stTmpV1, *p_stTmpV2;
    MTH3D_tdstVector    *p_stResultVector = &M_GetSetParam_stVertexValue(p_stValue);
    HIE_tdxHandleToSuperObject hNewSuperObjPerso;

    fn_vGetUltraOperatorPerso(
        fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);

    POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),
                              &p_stTmpV0, &p_stTmpV1, &p_stTmpV2);

    MTH3D_M_vNegVector(p_stResultVector, p_stTmpV1);
    M_GetSetParam_Type(p_stValue) = E_vt_Vector;
    return p_stTree;
}

/* 0x00478AA0 */
tdstNodeInterpret *__cdecl fn_p_st3DFunc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);
  unsigned char ucChannel;
  long lGlobalAxis = 1;
  MTH3D_tdstVector stDstVector;
  POS_tdstCompletePosition *hObjectMatrix;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

  MTH3D_M_vNullVector(&stDstVector);

	switch ( eFuncId )
	{
	case eFunc_GetPersoZoomFactor:

		lGlobalAxis = 0;
		break;

	case eFunc_GetModuleRelativePosition:
	case eFunc_GetModuleZoomFactor:

		lGlobalAxis = 0;

	case eFunc_GetModuleAbsolutePosition:
	case eFunc_GetModuleSighting:
		{
		  HIE_tdxHandleToSuperObject hChannelSuperObject;

			M_EvalNextParameter(p_stValue);
			ucChannel = M_GetSetParam_lValue(p_stValue);

			if ( ucChannel == C_ucUnknownChannel )
			{
				M_Full_GetSetParam_p_stVertex(p_stValue,&stDstVector);
				return fn_p_stSwapNextParameter(p_stTree);
				break;
			}

			hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

			if ( hChannelSuperObject )
			{

				hNewSuperObjPerso = hChannelSuperObject;
			}

			if ( eFuncId == eFunc_GetModuleSighting )
			{
				M_EvalNextParameter(p_stValue);
				lGlobalAxis = M_GetSetParam_lValue(p_stValue);
			}

		}

	case eFunc_GetPersoBanking:
	case eFunc_GetPersoHorizon:

		break;

	default:
		M_AIFatalError(E_uwAIFatalNotValidFunction);
		return p_stTree;
		break;
	}

  hObjectMatrix = lGlobalAxis ? HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso) : HIE_fn_hGetSuperObjectMatrix(hNewSuperObjPerso);

  switch ( eFuncId )
  {
	case eFunc_GetPersoBanking:
		{
			MTH3D_tdstVector stV1, stV2;

			struct DNM_stDynamics * p_stDynamic;
			MS_tdxHandleToDynam     h_Dynam;

			h_Dynam = M_GetMSHandle (hNewSuperObjPerso,Dynam);
			if ( h_Dynam != 0 )
			{
				p_stDynamic = fn_p_stDynamGetDynamics (h_Dynam);
				if (( p_stDynamic != 0 ) && DNM_M_bDynamicsIsTilt (p_stDynamic))
				{
					MTH3D_M_vSetVectorElements (& stDstVector , MTH_C_ZERO , MTH_C_ZERO , MTH_C_ONE);
					break;
				}
			}

			POS_fn_vGetRotationMatrix(hObjectMatrix, &stV1, &stV2, &stDstVector);
		}
		break;

	case eFunc_GetPersoHorizon:
		{
			MTH3D_tdstVector stV2, stV3;

			POS_fn_vGetRotationMatrix(hObjectMatrix, &stDstVector, &stV2, &stV3);
		}
		break;

	case eFunc_GetModuleSighting:
		{
			MTH3D_tdstVector stV1, stV3;
			POS_fn_vGetRotationMatrix(hObjectMatrix, &stV1, &stDstVector, &stV3);

			MTH3D_M_vNegVector(&stDstVector, &stDstVector);

		}
		break;

	case eFunc_GetModuleZoomFactor:
	case eFunc_GetPersoZoomFactor:
		{
			MTH3D_tdstVector stV1, stV2, stV3;

			POS_fn_vGetScaleMatrix(hObjectMatrix, &stV1, &stV2, &stV3);

			MTH3D_M_vSetVectorElements(&stDstVector, MTH3D_M_xNormVector(&stV1), MTH3D_M_xNormVector(&stV2), MTH3D_M_xNormVector(&stV3));
		}
		break;

  case eFunc_GetModuleRelativePosition:
  case eFunc_GetModuleAbsolutePosition:

	POS_fn_vGetTranslationVector(hObjectMatrix, &stDstVector);
		break;
	default:
break;
  }

  M_Full_GetSetParam_p_stVertex(p_stValue, &stDstVector);
  return p_stTree;
}

/* 0x00478E10 */
tdstNodeInterpret *__cdecl fn_p_stNamesFunc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);

    switch ( eFuncId )
    {
    case eFunc_GetInputEntryName:
        {
            IPT_tdxHandleToEntryElement IPT_xHandle;

            M_EvalNextParameter(p_stValue);
            IPT_xHandle = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(p_stValue);
            SAF_M_AssertWithMsg(IPT_fn_szGetEntryActionName(IPT_xHandle), "Input handle n'a pas de nom");

            M_Full_GetSetParam_String(p_stValue, IPT_fn_szGetEntryActionName(IPT_xHandle));
        }
        return p_stTree;
        break;

    case eFunc_GetFormattedTextInfo:
        {
            unsigned char ucArrayStartCharId, ucArrayEndCharId, ucArrayPosVectorId, ucMaxNbLines, ucCurrentLine;
            tdstTfmtStatus stStatus;
            tdstTfmtLineResults *d_stLineResults;
            MTH_tdxReal xScreenWidth;
            char *pszString;

            M_EvalNextParameter(p_stValue);
            pszString = (char *)fn_szGetStringFromTextOrStringParam(p_stValue);
            M_EvalNextParameter(p_stValue);
            xScreenWidth = M_ReturnParam_xValue(p_stValue);
            ucArrayStartCharId = (unsigned char) M_ucVarIdInterpret(p_stTree);
            p_stTree ++;
            ucArrayEndCharId = (unsigned char) M_ucVarIdInterpret(p_stTree);
            p_stTree ++;
            ucArrayPosVectorId = (unsigned char) M_ucVarIdInterpret(p_stTree);
            p_stTree ++;
            M_EvalNextParameter(p_stValue);
            ucMaxNbLines = M_ReturnParam_lValue(p_stValue);

            d_stLineResults = (tdstTfmtLineResults *) alloca(sizeof(tdstTfmtLineResults) * ucMaxNbLines);

            ucMaxNbLines = ucCurrentLine = TFMT_wPositionModulesAccordingToText(&stStatus, p_SuperObjPerso, pszString, 0, -1, xScreenWidth, d_stLineResults, ucMaxNbLines);

            while ( ucCurrentLine -- )
            {
                M_Full_GetSetParam_Integer(p_stValue, d_stLineResults[ucCurrentLine].wStartChar);
                if ( fn_ucSetDsgVar(ucArrayStartCharId, ucCurrentLine, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue) == C_INVALID_SET )
                    break;
                M_Full_GetSetParam_Integer(p_stValue, d_stLineResults[ucCurrentLine].wEndChar);
                if ( fn_ucSetDsgVar(ucArrayEndCharId, ucCurrentLine, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue) == C_INVALID_SET )
                    break;
                M_Full_GetSetParam_p_stVertex(p_stValue, &d_stLineResults[ucCurrentLine].stLineOrigin);
                if ( fn_ucSetDsgVar(ucArrayPosVectorId, ucCurrentLine, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue) == C_INVALID_SET )
                    break;
            }

            M_Full_GetSetParam_Integer(p_stValue, ucMaxNbLines);
        }
        return p_stTree;
        break;

    case eFunc_GetSlotName:
        {
            long  lSlotId;

            M_EvalNextParameter(p_stValue);
            lSlotId = M_ReturnParam_lValue(p_stValue);

            if (lSlotId == 0) { GAM_PC_fn_lEnsureDefaultSaveSlot(); lSlotId = 1; }

            strncpy(AI_PC_szSlotNameBuf, fn_szRecupSlotName(lSlotId), 3);
            AI_PC_szSlotNameBuf[3] = '\0';
            M_Full_GetSetParam_String(p_stValue, AI_PC_szSlotNameBuf);
        }
        return p_stTree;
        break;

    case eFunc_GetSlotScore:
        {
            long  lSlotId;

            M_EvalNextParameter(p_stValue);
            lSlotId = M_ReturnParam_lValue(p_stValue);

            if (lSlotId == 0) { GAM_PC_fn_lEnsureDefaultSaveSlot(); lSlotId = 1; }

            strcpy(AI_PC_szSlotScoreBuf, fn_szRecupSlotName(lSlotId) + 3);
            AI_PC_szSlotScoreBuf[5] = '\0';
            M_Full_GetSetParam_String(p_stValue, AI_PC_szSlotScoreBuf);
        }
        return p_stTree;
        break;

    case eFunc_GetSlotDate:
        {
            long  lSlotId;

            M_EvalNextParameter(p_stValue);
            lSlotId = M_ReturnParam_lValue(p_stValue);

            if (lSlotId == 0) { GAM_PC_fn_lEnsureDefaultSaveSlot(); lSlotId = 1; }

            strncpy(AI_PC_szSlotDateBuf, GAM_PC_fn_szFormatSaveSlotDate(GAM_PC_fn_lGetSaveSlotId(lSlotId)), 0x0B);
            AI_PC_szSlotDateBuf[0x0B] = '\0';
            M_Full_GetSetParam_String(p_stValue, AI_PC_szSlotDateBuf);
        }
        return p_stTree;
        break;

    case eFunc_GetStringCharAt:
        {
            register short wCpt = 0;
            short wIndexInString = 0;
            char *pszString = NULL;

            M_EvalNextParameter(p_stValue);
            pszString = (char *)fn_szGetStringFromTextOrStringParam(p_stValue);

            M_EvalNextParameter(p_stValue);
            wIndexInString = M_GetSetParam_lValue(p_stValue);

            while( pszString[wCpt++] == '/')
            {
                while( pszString[wCpt++] != ':' )
                {}
            }
            wIndexInString += wCpt-1;

            if ( (wIndexInString>= 0) && (wIndexInString < (short) strlen(pszString)) )
            {
                M_Full_GetSetParam_Integer(p_stValue, pszString[wIndexInString]);
            }
            else
            {
                M_Full_GetSetParam_Integer(p_stValue, 0);
            }
        }
        return p_stTree;
        break;

    default:
        return p_stTree;
        break;
    }
}
GMT_tdxMask __cdecl fn_xMaskOfObstacle(DNM_tdstObstacle *_p_stObstacle)
{
	if ( _p_stObstacle )
	{
		GMT_tdxHandleToGameMaterial	hGameMaterial = DNM_M_hObstacleGetCollidedMaterial(_p_stObstacle);
		if ( GMT_fn_b_ulIsValid(hGameMaterial) )
		{
			GMT_tdxHandleToCollideMaterial hMaterialCollide = GMT_fn_hGetCollideMaterial(hGameMaterial);
			if (hMaterialCollide && ( hMaterialCollide != GMT_C_InvalidCollideMaterial ))
				return GMT_fn_hGetCollideMaterialIdentifier(hMaterialCollide);
		}
	}
	return (GMT_tdxMask) 0;
}

/* 0x00479260 */
tdstNodeInterpret *__cdecl fn_p_stGetCollidePoint(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree - 1);
    DNM_tdstReport       *p_stDynamReport = NULL;
    DNM_tdstObstacle     *p_stObstacle = NULL;
    GMT_tdxMask           xMask = (GMT_tdxMask) 0;

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

    SAF_M_AssertWithMsg(DNM_M_bDynamicsIsCollisionReport(fn_p_stDynamGetDynamics(M_GetMSHandle(hNewSuperObjPerso,Dynam))), "la mecanique a besoin du rapport de collisions pour cet appel");

    p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso);

    switch ( eFuncId )
    {
    case eFunc_GetCollideMaterialType:
        {
            unsigned long ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);
            if ( (ulSurfState & C_WOT_ulMobile) == C_WOT_ulMobile )
            {
                p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);
            }
            if ( (ulSurfState & C_WOT_ulGround) == C_WOT_ulGround )
            {
                p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);

            }
            if ( (ulSurfState & C_WOT_ulWall) == C_WOT_ulWall )
            {
                p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);
            }
            if ( (ulSurfState & C_WOT_ulWater) == C_WOT_ulWater )
            {
                p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);
            }
            if ( (ulSurfState & C_WOT_ulCeiling) == C_WOT_ulCeiling )
            {
                p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);
            }
            if ( ulSurfState == C_WOT_ulNoObstacle )
            {
                p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
                xMask |= fn_xMaskOfObstacle(p_stObstacle);
            }
        }
        M_Full_GetSetParam_Mask(p_stValue, xMask);
        return p_stTree;
        break;

    case eFunc_GetCollideMaterialType2:
        {
            long lWhichObstacle;
            M_EvalNextParameter(p_stValue);
            lWhichObstacle = M_GetSetParam_lValue(p_stValue);
            switch ( lWhichObstacle )
            {
            default:
                SAF_M_AssertWithMsg(FALSE, "l'obstacle specifie n'est pas valide");
                M_Full_GetSetParam_Mask(p_stValue, (GMT_tdxMask) 0);
                return p_stTree;
                break;

            case 0:
                p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
                break;

            case 1:
                p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
                break;

            case 2:
                p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
                break;

            case 3:
                p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
                break;

            case 4:
                p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
                break;

            case 5:
                p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
                break;
            }
            M_Full_GetSetParam_Mask(p_stValue, fn_xMaskOfObstacle(p_stObstacle));
        }
        return p_stTree;
        break;

    case eFunc_GetCollidePoint2:
        {
            MTH3D_tdstVector stNullVector = { MTH_C_ZERO, MTH_C_ZERO, MTH_C_ZERO };
            long lWhichObstacle;
            M_EvalNextParameter(p_stValue);
            lWhichObstacle = M_GetSetParam_lValue(p_stValue);
            switch ( lWhichObstacle )
            {
            default:
                SAF_M_AssertWithMsg(FALSE, "l'obstacle specifie n'est pas valide");
                M_Full_GetSetParam_p_stVertex(p_stValue, &stNullVector);
                return p_stTree;
                break;

            case 0:
                p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
                break;

            case 1:
                p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
                break;

            case 2:
                p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
                break;

            case 3:
                p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
                break;

            case 4:
                p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
                break;

            case 5:
                p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
                break;
            }
            M_Full_GetSetParam_p_stVertex(p_stValue, DNM_M_p_stObstacleGetContact(p_stObstacle));
        }
        return p_stTree;
        break;

    case eFunc_GetHandsCollidePoint:
        {
            MTH3D_tdstVector *p_stCollidePoint = &M_GetSetParam_stVertexValue(p_stValue);
            DNM_tdstObstacle *p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);

            M_GetSetParam_Type(p_stValue) = E_vt_Vector;

            if ( GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stObstacle),0x0002) )
            {
                *p_stCollidePoint = *DNM_M_p_stObstacleGetContact(p_stObstacle);
            }
            else
            {
                MTH3D_M_vNullVector(p_stCollidePoint);
            }
        }
        return (p_stTree);
        break;

    case eFunc_GetCollidePoint:
        {
            DNM_tdstObstacle *p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
            M_Full_GetSetParam_p_stVertex(p_stValue, DNM_M_p_stObstacleGetContact(p_stObstacle));
        }
        return (p_stTree);
        break;

    case eFunc_GetCollideRate2:
        {
            long lWhichObstacle;
            M_EvalNextParameter(p_stValue);
            lWhichObstacle = M_GetSetParam_lValue(p_stValue);
            switch ( lWhichObstacle )
            {
            default:
                SAF_M_AssertWithMsg(FALSE, "l'obstacle specifie n'est pas valide");
                M_Full_GetSetParam_Float(p_stValue, MTH_C_ZERO);
                return p_stTree;
                break;

            case 0:
                p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
                break;

            case 1:
                p_stObstacle = DNM_M_p_stReportGetGround(p_stDynamReport);
                break;

            case 2:
                p_stObstacle = DNM_M_p_stReportGetWall(p_stDynamReport);
                break;

            case 3:
                p_stObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);
                break;

            case 4:
                p_stObstacle = DNM_M_p_stReportGetWater(p_stDynamReport);
                break;

            case 5:
                p_stObstacle = DNM_M_p_stReportGetCeil(p_stDynamReport);
                break;
            }
            M_Full_GetSetParam_Float(p_stValue,DNM_M_xObstacleGetRate(p_stObstacle));
        }
        return p_stTree;
        break;

    case eFunc_GetCollideRate:
        {
            DNM_tdstObstacle *p_stObstacle = DNM_M_p_stReportGetObstacle(p_stDynamReport);
            M_Full_GetSetParam_Float(p_stValue, MTH_C_ONE);
            M_Full_GetSetParam_Float(p_stValue,DNM_M_xObstacleGetRate(p_stObstacle));
        }
        return (p_stTree);
        break;

    default:
        break;
    }

    M_AIFatalError(E_uwAIFatalNotValidFunction);
    return(p_stTree);
}

/* 0x00479680 */
tdstNodeInterpret *__cdecl fn_p_stGetLastCollisionActor(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject p_SuperObjPersoTreated = NULL;
	HIE_tdxHandleToSuperObject p_SuperObjCollidedActor = NULL;
	tdstGetSetParam stParam		;

	if (eFuncId==eFunc_GetLastCollisionActor)
	{

		M_EvalNextParameter(&stParam);
		p_SuperObjPersoTreated=M_GetSetParam_p_stSupObjValue(&stParam);

		SAF_M_AssertWithMsg(p_SuperObjPersoTreated, "l'acteur specifie est nul");

		p_SuperObjCollidedActor = fn_hSuperObjectGetLastCollidedCharacter(p_SuperObjPersoTreated);

		M_Full_GetSetParam_Perso(p_stValue,p_SuperObjCollidedActor);

		return (p_stTree);
	}
	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x00479720 */
tdstNodeInterpret *__cdecl fn_p_stGetCollision(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	MTH3D_tdstVector *p_stPoint;
	MTH3D_tdstVector *p_stVector,stVectorSave;
	unsigned long ulMode;
	BOOL	bCompute = FALSE;

	M_EvalNextParameter(p_stValue);
	p_stPoint=&M_GetSetParam_stVectorValue(p_stValue);
	if (!MTH3D_M_bEqualVector (&g_stCollideParameterPoint,p_stPoint))
	{
		MTH3D_M_vCopyVector (&g_stCollideParameterPoint,p_stPoint);
		bCompute = TRUE;
	}

	M_EvalNextParameter(p_stValue);
	p_stVector=&M_GetSetParam_stVectorValue(p_stValue);
	if (!MTH3D_M_bEqualVector (&g_stCollideParameterVector,p_stVector))
	{
		MTH3D_M_vCopyVector (&g_stCollideParameterVector,p_stVector);
		bCompute = TRUE;
	}

	M_EvalNextParameter(p_stValue);
	ulMode=M_GetSetParam_ulValue (p_stValue);

	if (bCompute ||
		g_ulCollideTimeCounter != g_stEngineStructure.stEngineTimer.ulCurrentTimerCount ||
		g_ulMode != ulMode
	)
	{
		MTH3D_M_vCopyVector (&stVectorSave,&g_stCollideParameterVector);
		g_ulCollideTimeCounter = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
		g_hSuperObjectHit = NULL;
		g_ulMode = ulMode;
		g_xMask = 0;
		fn_vComputeCollideResult (p_SuperObjPerso);
		MTH3D_M_vCopyVector (&g_stCollideParameterVector,&stVectorSave);
	}

	switch (eFuncId)
	{
		case eFunc_GetCollisionPoint:
		M_Full_GetSetParam_p_stVertex(p_stValue,&g_stCollideResultPoint);
		break;

		case eFunc_GetCollisionVector:
		M_Full_GetSetParam_p_stVertex(p_stValue,&g_stCollideResultVector);
		SAF_M_AssertWithMsg(
			MTH3D_M_bIsNullVector(&g_stCollideResultVector) || MTH_M_bEqualWithEpsilon(MTH3D_M_xNormVector(&g_stCollideResultVector), MTH_C_ONE, MTH_C_EpsilonPlus),
			"erreur interne du moteur: la normale calculee n'est pas normee!"
		);
		break;

		case eFunc_GetCollisionPerso:
		M_Full_GetSetParam_Perso(p_stValue,g_hSuperObjectHit);
		break;

		default:
break;
	}

	g_ulOverRideRayTraceSpoMask = HIE_C_Flag_ulNotHitByRayTrace;

	return(p_stTree);
}

/* 0x00479910 */
tdstNodeInterpret *__cdecl fn_p_stGetCollisionWithCollideMaterial(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	MTH3D_tdstVector *p_stPoint;
	MTH3D_tdstVector *p_stVector,stVectorSave;
	unsigned long ulMode;
	unsigned long xTestedMask;
	BOOL	bCompute = FALSE;

	M_EvalNextParameter(p_stValue);
	p_stPoint=&M_GetSetParam_stVectorValue(p_stValue);
	if (!MTH3D_M_bEqualVector (&g_stCollideParameterPoint,p_stPoint))
	{
		MTH3D_M_vCopyVector (&g_stCollideParameterPoint,p_stPoint);
		bCompute = TRUE;
	}

	M_EvalNextParameter(p_stValue);
	p_stVector=&M_GetSetParam_stVectorValue(p_stValue);
	if (!MTH3D_M_bEqualVector (&g_stCollideParameterVector,p_stVector))
	{
		MTH3D_M_vCopyVector (&g_stCollideParameterVector,p_stVector);
		bCompute = TRUE;
	}

	M_EvalNextParameter(p_stValue);
	ulMode=M_GetSetParam_ulValue (p_stValue);

	M_EvalNextParameter(p_stValue);
	 xTestedMask = (unsigned long) M_GetSetParam_xMaskValue(p_stValue);

	if (bCompute ||
		g_ulCollideTimeCounter != g_stEngineStructure.stEngineTimer.ulCurrentTimerCount ||
		g_ulMode != ulMode
	)
	{
		MTH3D_M_vCopyVector (&stVectorSave,&g_stCollideParameterVector);
		g_xMask = xTestedMask;
		g_ulCollideTimeCounter = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
		g_hSuperObjectHit = NULL;
		g_ulMode = ulMode;
		fn_vComputeCollideResult (p_SuperObjPerso);
		MTH3D_M_vCopyVector (&g_stCollideParameterVector,&stVectorSave);
		g_xMask = 0;
	}

	g_ulOverRideRayTraceSpoMask = HIE_C_Flag_ulNotHitByRayTrace;

	M_Full_GetSetParam_p_stVertex(p_stValue,&g_stCollideResultPoint);
	return(p_stTree);
}

/* 0x00479AC0 */
tdstNodeInterpret *__cdecl fn_p_stComputeRebondVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    MTH3D_tdstVector stNormalVector;
    MTH3D_tdstVector stInitVector;
    MTH_tdxReal      xCoefAbsorption;
    MTH3D_tdstVector stReactionVector;

    M_EvalNextParameter(p_stValue);
    stInitVector = M_GetSetParam_stVectorValue(p_stValue);

    M_EvalNextParameter(p_stValue);
    stNormalVector = M_GetSetParam_stVectorValue(p_stValue);
    SAF_M_AssertWithMsg(MTH_M_bEqualWithEpsilon(MTH3D_M_xNormVector(&stNormalVector), MTH_C_ONE, MTH_C_EpsilonPlus), "la normale n'est pas normee!");

    M_EvalNextParameter(p_stValue);
    xCoefAbsorption = M_ReturnParam_xValue(p_stValue);
    /* the retail compiler keeps the dot product and the reaction norm on the x87 stack (53 bits):
     * each component of the reaction vector is rounded once, at its store (MTH/MTH_def.h;
     * docs/DEVIATIONS.md 57) */
    {
        double dReactionNorm = -2.0 * ((double)MTH3D_M_xGetXofVector(&stInitVector) * MTH3D_M_xGetXofVector(&stNormalVector)
                                     + (double)MTH3D_M_xGetYofVector(&stInitVector) * MTH3D_M_xGetYofVector(&stNormalVector)
                                     + (double)MTH3D_M_xGetZofVector(&stInitVector) * MTH3D_M_xGetZofVector(&stNormalVector));

        MTH3D_M_vSetXofVector(&stReactionVector, (MTH_tdxReal)(dReactionNorm * MTH3D_M_xGetXofVector(&stNormalVector)));
        MTH3D_M_vSetYofVector(&stReactionVector, (MTH_tdxReal)(dReactionNorm * MTH3D_M_xGetYofVector(&stNormalVector)));
        MTH3D_M_vSetZofVector(&stReactionVector, (MTH_tdxReal)(dReactionNorm * MTH3D_M_xGetZofVector(&stNormalVector)));
    }

    MTH3D_M_vAddVector(&stReactionVector, &stReactionVector, &stInitVector);

    MTH3D_M_vMulScalarVector(&stReactionVector, xCoefAbsorption, &stReactionVector);

    M_Full_GetSetParam_p_stVertex(p_stValue,&stReactionVector);
    return (p_stTree);
}

/* 0x00479BE0 */
tdstNodeInterpret *__cdecl fn_p_stVectorAndAngle(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	unsigned char		ucPlan;
	ACP_tdxBool bASourceVectorIsNull = FALSE;

	MTH3D_tdstVector	stVectorU, stVectorV;
	MTH3D_tdstVector	stOrthVector;
	MTH_tdxReal xSin;
	MTH_tdxReal			xCos,xAngle,xTmp;

#define VectorNul(v) ( MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(&v), 1.0e-5f) && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(&v), 1.0e-5f) && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetZofVector(&v), 1.0e-5f) )

	M_EvalNextParameter(p_stValue);
	stVectorU = M_GetSetParam_stVectorValue(p_stValue);

	M_EvalNextParameter(p_stValue);
	stVectorV = M_GetSetParam_stVectorValue(p_stValue);

	if (VectorNul(stVectorU))
		bASourceVectorIsNull = TRUE;
	else
		MTH3D_M_vQuickNormalizeVector(&stVectorU, &stVectorU);
	if (VectorNul(stVectorV))
		bASourceVectorIsNull = TRUE;
	else
		MTH3D_M_vQuickNormalizeVector(&stVectorV, &stVectorV);

	switch (eFuncId)
	{
	case eFunc_VectorAngle :
		if ( bASourceVectorIsNull )
		{

			p_stTree = fn_p_stSkipThisArgument(p_stTree);

			xAngle = MTH_C_ZERO;
		}
		else
		{

			M_EvalNextParameter(p_stValue);
			ucPlan = M_GetSetParam_ucValue(p_stValue);

			xCos = MTH3D_M_xDotProductVector(&stVectorU,&stVectorV);
			if ( MTH_M_bGreater(xCos,MTH_C_ONE) )
				xCos = MTH_C_ONE;
			else if ( MTH_M_bLess(xCos,MTH_C_MinusONE) )
				xCos = MTH_C_MinusONE;
			xAngle = MTH_M_xACos(xCos);

			switch ( ucPlan )
			{
			case C_ucPlanxOy :
				xTmp = MTH_M_xSub(MTH_M_xMul(stVectorU.xX,stVectorV.xY), MTH_M_xMul(stVectorU.xY,stVectorV.xX));
				if ( MTH_M_bLessZero(xTmp) )
					xAngle = MTH_M_xNeg(xAngle);
				break;

			case C_ucPlanyOz :
				xTmp = MTH_M_xSub(MTH_M_xMul(stVectorU.xY,stVectorV.xZ), MTH_M_xMul(stVectorU.xZ,stVectorV.xY)) ;
				if ( MTH_M_bLessZero(xTmp) )
					xAngle = MTH_M_xNeg(xAngle);
				break;

			case C_ucPlanzOx :
				xTmp = MTH_M_xSub(MTH_M_xMul(stVectorU.xZ,stVectorV.xX), MTH_M_xMul(stVectorU.xX,stVectorV.xZ)) ;
				if ( MTH_M_bLessZero(xTmp) )
					xAngle = MTH_M_xNeg(xAngle);
			}
			xAngle = MTH_M_xRadToDeg(xAngle);
		}
		M_Full_GetSetParam_Float(p_stValue, xAngle);
		break;

	case eFunc_VectorCos :
		if ( bASourceVectorIsNull )
		{

			xCos = MTH_C_ONE;
		}
		else
		{

			xCos = MTH3D_M_xDotProductVector(&stVectorU,&stVectorV);

			if ( MTH_M_bGreater(xCos,MTH_C_ONE) )
				xCos = MTH_C_ONE;
			else if ( MTH_M_bLess(xCos,MTH_C_MinusONE) )
				xCos = MTH_C_MinusONE;
		}
		M_Full_GetSetParam_Float(p_stValue,xCos);
		break;

	case eFunc_VectorSin :
		if ( bASourceVectorIsNull )
		{

			p_stTree = fn_p_stSkipThisArgument(p_stTree);

			xSin = MTH_C_ZERO;
		}
		else
		{

			M_EvalNextParameter(p_stValue);
			ucPlan = M_GetSetParam_ucValue(p_stValue);

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stOrthVector,&stVectorU,&stVectorV);
			xSin = MTH3D_M_xQuickNormVector(&stOrthVector);

			switch (ucPlan)
			{
			case C_ucPlanxOy :
				if ( MTH_M_bLessZero(MTH3D_M_xGetZofVector(&stOrthVector)) )
					xSin = MTH_M_xNeg(xSin);
				break;

			case C_ucPlanyOz :
				if ( MTH_M_bLessZero(MTH3D_M_xGetXofVector(&stOrthVector)) )
					xSin = MTH_M_xNeg(xSin);
				break;

			case C_ucPlanzOx :
				if ( MTH_M_bLessZero(MTH3D_M_xGetYofVector(&stOrthVector)) )
					xSin = MTH_M_xNeg(xSin);

			default :
				break;
			}

			if ( MTH_M_bGreater(xSin,MTH_C_ONE) )
				xSin = MTH_C_ONE;
			else if ( MTH_M_bLess(xSin,MTH_C_MinusONE) )
				xSin = MTH_C_MinusONE;
		}
		M_Full_GetSetParam_Float(p_stValue,xSin);

	default :
		break;
	}
	return p_stTree;
	#undef VectorNul
}

/* 0x0047A150 */
tdstNodeInterpret *__cdecl fn_p_GetMechanicParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	MTH_tdxReal xNulValue = MTH_C_ZERO;

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if (!h_Dynam)
	{
		M_Full_GetSetParam_Float ( p_stValue, xNulValue );
		return (p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eFuncId)
	{
	case eFunc_GetMechanicGravityFactor :
		{
			MTH_tdxReal xGravity = DNM_M_xDynamicsGetGravityFactor (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xGravity );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicSlide	:
		{
			MTH_tdxReal xSlide = DNM_M_xDynamicsGetSlide (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xSlide );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicRebound	:
		{
			MTH_tdxReal xRebound = DNM_M_xDynamicsGetRebound (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xRebound );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicSlopeLimit	:
		{
			MTH_tdxReal xSlopeLimit = MTH_M_xTan (MTH_M_xDegToRad (DNM_M_xDynamicsGetSlopeLimit (pstDynamic)));
			M_Full_GetSetParam_Float ( p_stValue, xSlopeLimit );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicInertiaX	:
		{
			MTH_tdxReal xInertiaX = DNM_M_xDynamicsGetInertiaFactorX (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xInertiaX );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicInertiaY	:
		{
			MTH_tdxReal xInertiaY = DNM_M_xDynamicsGetInertiaFactorY (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xInertiaY );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicInertiaZ	:
		{
			MTH_tdxReal xInertiaZ = DNM_M_xDynamicsGetInertiaFactorZ (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xInertiaZ );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicTiltIntensity	:
		{
			MTH_tdxReal xTiltIntensity = DNM_M_xDynamicsGetTiltIntensity (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xTiltIntensity );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicTiltInertia	:
		{
			MTH_tdxReal xTiltInertia = DNM_M_xDynamicsGetTiltInertia (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xTiltInertia );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicTiltOrigin	:
		{
			MTH_tdxReal xTiltOrigin = DNM_M_xDynamicsGetTiltOrigin (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xTiltOrigin );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicMaxSpeed :
		{
			MTH3D_tdstVector stSpeedLimit;
			MTH3D_M_vCopyVector ( &stSpeedLimit, DNM_M_pDynamicsGetMaxSpeed (pstDynamic) );
			M_Full_GetSetParam_p_stVertex (p_stValue,&stSpeedLimit);
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicStreamPriority	:
		{
			MTH_tdxReal xStreamPriority = DNM_M_xDynamicsGetStreamPriority (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xStreamPriority );
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicStreamSpeed :
		{
			MTH3D_tdstVector stStreamSpeed;
			MTH3D_M_vCopyVector ( &stStreamSpeed, DNM_M_pDynamicsGetStreamSpeed (pstDynamic) );
			M_Full_GetSetParam_p_stVertex (p_stValue,&stStreamSpeed);
		}
		return (p_stTree);
		break;

	case eFunc_GetMechanicStreamFactor	:
		{
			MTH_tdxReal xStreamFactor = DNM_M_xDynamicsGetStreamFactor (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xStreamFactor );
		}
		return (p_stTree);
		break;

	case eFunc_GetSlideFactorX :
		{
			MTH_tdxReal xSlideFactorX = DNM_M_xDynamicsGetSlideFactorX (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xSlideFactorX );
		}
		return (p_stTree);
		break;

	case eFunc_GetSlideFactorY :
		{
			MTH_tdxReal xSlideFactorY = DNM_M_xDynamicsGetSlideFactorY (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xSlideFactorY );
		}
		return (p_stTree);
		break;

	case eFunc_GetSlideFactorZ :
		{
			MTH_tdxReal xSlideFactorZ = DNM_M_xDynamicsGetSlideFactorZ (pstDynamic);
			M_Full_GetSetParam_Float ( p_stValue, xSlideFactorZ );
		}
		return (p_stTree);
		break;

	case eFunc_GetSpeedAnim :
		M_Full_GetSetParam_p_stVertex (p_stValue,DNM_M_p_stDynamicsGetSpeedAnim (pstDynamic));
		return (p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x0047A3E0 */
tdstNodeInterpret *__cdecl fn_p_GetHierarchyLink(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	HIE_tdxHandleToSuperObject hFather;
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return (p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eFuncId)
	{
	case eFunc_HierGetFather :

	hFather = hNewSuperObjPerso;
		do
		{
			hFather = HIE_fn_hGetSuperObjectFather (hFather);
		}
		while (HIE_fn_bIsSuperObjectValid (hFather) && HIE_fn_ulGetSuperObjectType(hFather)!=HIE_C_ulActor);

		M_Full_GetSetParam_Perso(p_stValue,hFather);
		return (p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x0047A490 */
tdstNodeInterpret *__cdecl fn_p_GetPriviligedActivationZdx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam					stParam;
	HIE_tdxHandleToSuperObject		hPerso;
	long							lZoneNumber;
	tdeCollSetPrivilegedActivation	ePrivilege;
	enum tdeFuncId_					eFuncId = M_eFuncIdInterpret(p_stTree-1);
	MS_tdxHandleToCollSet hCollSet;

  fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

	hCollSet = M_GetMSHandle(hPerso,CollSet);

	M_EvalNextParameter( &stParam );
	lZoneNumber = (long) M_GetSetParam_lZDMIdValue( &stParam );
	lZoneNumber--;

	switch( eFuncId )
	{
	case eFunc_GetActivationZDD:
		ePrivilege = CS_fn_eGetPrivilegedActivationZone( C_ucTypeZdd, hCollSet, (unsigned short)lZoneNumber );
		M_Full_GetSetParam_Integer(p_stValue, (unsigned short)ePrivilege);
		break;

	case eFunc_GetActivationZDM:
		ePrivilege = CS_fn_eGetPrivilegedActivationZone( C_ucTypeZdm, hCollSet, (unsigned short)lZoneNumber );
		M_Full_GetSetParam_Integer(p_stValue, (unsigned short)ePrivilege);
		break;
	case eFunc_GetActivationZDE:
		ePrivilege = CS_fn_eGetPrivilegedActivationZone( C_ucTypeZde, hCollSet, (unsigned short)lZoneNumber );
		M_Full_GetSetParam_Integer(p_stValue, (unsigned short)ePrivilege);
		break;
	case eFunc_GetActivationZDR:
		ePrivilege = CS_fn_eGetPrivilegedActivationZone( C_ucTypeZdr, hCollSet, (unsigned short)lZoneNumber );
		M_Full_GetSetParam_Integer(p_stValue, (unsigned short)ePrivilege);
		break;

	default:

		M_AIFatalError(E_uwAIFatalNotValidFunction);
		return(p_stTree);
		break;
	}

	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_GetComputationFrequency(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    HIE_tdxHandleToSuperObject		hPerso;
    unsigned char        ucFrequency;
    enum tdeFuncId_      eFuncId = M_eFuncIdInterpret(p_stTree - 1);

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hPerso);

    switch( eFuncId )
    {
    case eFunc_GetBrainFrequency:
        ucFrequency = fn_uc3dDataGetBrainComputationFrequency( M_GetMSHandle(hPerso,3dData) );
        M_GetSetParam_lValue(p_stValue) = ucFrequency;   /* FIX(BUGS.md#46) */
        M_GetSetParam_Type	 (p_stValue) = E_vt_0To255;
        break;

    case eFunc_GetCollisionFrequency:
        ucFrequency = fn_ucCollSetGetCollComputeFrequency( M_GetMSHandle(hPerso,CollSet) );
        M_GetSetParam_lValue(p_stValue) = ucFrequency;   /* FIX(BUGS.md#46) */
        M_GetSetParam_Type	 (p_stValue) = E_vt_0To255;
        break;

    case eFunc_GetLightFrequency:
        ucFrequency = fn_uc3dDataGetLightComputationFrequency( M_GetMSHandle(hPerso,3dData) );
        M_GetSetParam_lValue(p_stValue) = ucFrequency;   /* FIX(BUGS.md#46) */
        M_GetSetParam_Type	 (p_stValue) = E_vt_0To255;
        break;

    default:

        M_AIFatalError(E_uwAIFatalNotValidFunction);
        return(p_stTree);
        break;
    }

    return(p_stTree);
}
/* 0x0047A660 */
tdstNodeInterpret *__cdecl fn_p_ComputeJumpImpulsion(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam					stParam;
	HIE_tdxHandleToSuperObject		hPerso;
	enum tdeFuncId_					eFuncId = M_eFuncIdInterpret(p_stTree-1);
	MTH3D_tdstVector				stStartPosition;
	MTH3D_tdstVector				stEndPosition;
	MTH3D_tdstVector				stImpulsion;
	MTH3D_tdstVector				stNullVector;
	MTH_tdxReal						xDeltaZ;
	MTH_tdxReal						xZmax;
	MTH_tdxReal						xG;
	MTH_tdxReal xa, xb;
	struct DNM_stDynamics			*p_stDynamic;
	MS_tdxHandleToDynam				h_Dynam;

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

	MTH3D_M_vNullVector(&stNullVector);

	M_EvalNextParameter(&stParam);
	stStartPosition=M_GetSetParam_stVectorValue(&stParam);

	M_EvalNextParameter(&stParam);
	stEndPosition=M_GetSetParam_stVectorValue(&stParam);

	M_EvalNextParameter(&stParam);
	xDeltaZ = M_ReturnParam_xValue(&stParam);

	if (MTH_M_bLess ( xDeltaZ, MTH_C_ZERO ))
	{
		M_Full_GetSetParam_p_stVertex(p_stValue,&stNullVector);
		return(p_stTree);
	}

	xZmax = MTH_M_xAdd ( xDeltaZ, MTH3D_M_xGetZofVector(&stEndPosition) );
	if (MTH_M_bLess(xZmax,MTH3D_M_xGetZofVector(&stStartPosition)))
		xZmax = MTH_M_xAdd ( xDeltaZ, MTH3D_M_xGetZofVector(&stStartPosition) );

	MTH3D_M_vNullVector (&stImpulsion);
	MTH3D_M_vNullVector (&stNullVector);
	M_Full_GetSetParam_p_stVertex(p_stValue,&stImpulsion);

	h_Dynam = M_GetMSHandle(hPerso,Dynam);
	if (!h_Dynam)
	{
		M_Full_GetSetParam_p_stVertex(p_stValue,&stNullVector);
		return(p_stTree);
	}
	p_stDynamic = fn_p_stDynamGetDynamics(h_Dynam);
	if (!p_stDynamic)
	{
		M_Full_GetSetParam_p_stVertex(p_stValue,&stNullVector);
		return (p_stTree);
	}

	xG = DNM_M_xDynamicsGetGravityFactor (p_stDynamic);
	if (MTH_M_bIsNull(xG))
	{
		M_Full_GetSetParam_p_stVertex(p_stValue,&stNullVector);
		return (p_stTree);
	}

    /* the retail compiler keeps the product under the root, the discriminant, the time and the two
     * differences on the x87 stack (53 bits): z, x and y are rounded once at their store
     * (MTH/MTH_def.h; docs/DEVIATIONS.md 51) */
    {
        double dDelta, dTime;

        MTH3D_M_vSetZofVector(&stImpulsion, (MTH_tdxReal)sqrt(((double)xZmax - MTH3D_M_xGetZofVector(&stStartPosition)) * 2.0 * xG));

        xa = MTH_M_xMul(xG, MTH_C_MinusInv2);
        xb = MTH3D_M_xGetZofVector(&stImpulsion);
        dDelta = (double)xb * xb
               - ((double)MTH3D_M_xGetZofVector(&stStartPosition) - MTH3D_M_xGetZofVector(&stEndPosition)) * xa * 4.0;
        if (dDelta < 0.0)
        {
            M_Full_GetSetParam_p_stVertex(p_stValue, &stNullVector);
            return (p_stTree);
        }

        dTime = ((double)MTH_M_xNeg(xb) - sqrt(dDelta)) / ((double)xa + xa);

        MTH3D_M_vSetXofVector(&stImpulsion, (MTH_tdxReal)(((double)MTH3D_M_xGetXofVector(&stEndPosition) - MTH3D_M_xGetXofVector(&stStartPosition)) / dTime));

        MTH3D_M_vSetYofVector(&stImpulsion, (MTH_tdxReal)(((double)MTH3D_M_xGetYofVector(&stEndPosition) - MTH3D_M_xGetYofVector(&stStartPosition)) / dTime));
    }

	M_Full_GetSetParam_p_stVertex(p_stValue,&stImpulsion);
	return(p_stTree);
}

/* 0x0047A8E0 */
tdstNodeInterpret *__cdecl fn_p_GetBooleanInArray(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_             eFuncId = M_eFuncIdInterpret(p_stTree-1);
	AI_tdstMind *               p_stMind;
	unsigned char               ucArrayId;
	unsigned long               ulFirstIndex;
	unsigned long               ulIndexFirstLong;
	unsigned long               ulIndexFirstBit;

	M_vEvalNextVarId(p_stMind, ucArrayId);

	M_EvalNextParameter(p_stValue);
	ulFirstIndex = M_GetSetParam_lValue(p_stValue);
	SAF_M_AssertWithMsg(ulFirstIndex, "L'index doit etre > 0")

	ulFirstIndex--;

	ulIndexFirstLong = (ulFirstIndex >> 5);
	ulIndexFirstBit	 = (ulFirstIndex & 31);

	M_Full_GetSetParam_Integer(p_stValue , 0);

	switch(eFuncId)
	{
	case eFunc_GetBooleanInArray:
		{
			if (fn_ucGetDsgVar(ucArrayId , (unsigned char) ulIndexFirstLong , p_stMind , p_stValue) == C_VALID_GET)
			{
				unsigned long ulValue = M_GetSetParam_lValue(p_stValue);

				M_Full_GetSetParam_Integer(p_stValue , (ulValue & (1 << ulIndexFirstBit)) ? TRUE : FALSE);
			}
			break;
		}
	case eFunc_GetNumberOfBooleanInArray:
		{
			unsigned long ulLastIndex;
			unsigned long ulIndexLastLong;
			unsigned long ulIndexLastBit;
			unsigned long ulNumberOfBits;
			unsigned long ulIndexLong;

			M_EvalNextParameter(p_stValue);
			ulLastIndex = M_GetSetParam_lValue(p_stValue);
			SAF_M_AssertWithMsg((ulLastIndex >= ulFirstIndex), "Le second index doit etre > au premier")
			ulLastIndex--;

			ulIndexLastLong = (ulLastIndex >> 5);
			ulIndexLastBit  = (ulLastIndex & 31);

			ulNumberOfBits = 0;
			for (ulIndexLong = ulIndexFirstLong ; ulIndexLong <= ulIndexLastLong ; ulIndexLong++)
			{
				if (fn_ucGetDsgVar(ucArrayId , (unsigned char) ulIndexLong , p_stMind , p_stValue) == C_VALID_GET)
				{
					unsigned long ulValue		= M_GetSetParam_lValue(p_stValue);
					unsigned long ulFirstBit	= (ulIndexLong == ulIndexFirstLong ? ulIndexFirstBit :  0);
					unsigned long ulLastBit		= (ulIndexLong == ulIndexLastLong  ? ulIndexLastBit	 : 31);
					unsigned long ulIndexBit;

					for (ulIndexBit = ulFirstBit ; ulIndexBit <= ulLastBit ; ulIndexBit++)
					{
						if (ulValue & (1<<ulIndexBit))      ulNumberOfBits++;
					}
				}
			}
			M_Full_GetSetParam_Integer(p_stValue , ulNumberOfBits);
			break;
		}

	default:

		M_AIFatalError(E_uwAIFatalNotValidFunction);
		return(p_stTree);
		break;
	}
	return(p_stTree);
}

/* 0x0047AA70 */
tdstNodeInterpret *__cdecl fn_p_stGetButtonName(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam stParam;
	IPT_tdxHandleToEntryElement IPT_xHandle;
	M_EvalNextParameter(&stParam);

    IPT_xHandle = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);

	M_Full_GetSetParam_String(p_stValue, IPT_fn_szGetStringOf(IPT_xHandle));
	return(p_stTree);
}
/* 0x0047AAB0 */
tdstNodeInterpret *__cdecl fn_p_stGetDriversAvailable(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    long lDriver = 0;

    M_Full_GetSetParam_Integer(p_stValue, lDriver);
    return(p_stTree);
}

/* 0x0047AAD0 */
tdstNodeInterpret *__cdecl fn_p_stGetCurrentLanguageId(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue,(long)g_stEngineStructure.ucCurrentLanguage);
    return(p_stTree);
}

/* 0x0047AAF0 */
tdstNodeInterpret *__cdecl fn_p_stGetNbLanguages(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue,(long)g_stEngineStructure.ucNbLanguages);
    return(p_stTree);
}

/* 0x0047AB10 */
tdstNodeInterpret *__cdecl fn_p_stGetLanguageText(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam stParam;
	M_EvalNextParameter(&stParam);

	M_Full_GetSetParam_String(p_stValue,g_stEngineStructure.p_stLanguageTable[M_GetSetParam_lValue(&stParam)].szLanguageText);
	return(p_stTree);
}

/* 0x0047AB50 */
tdstNodeInterpret *__cdecl fn_p_stTextToInt(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam stParam;
    char *pszString;

    M_EvalNextParameter(&stParam);
    pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

    M_Full_GetSetParam_Integer(p_stValue, atoi(pszString));

    return(p_stTree);
}

/* 0x0047ABA0 */
tdstNodeInterpret *__cdecl fn_p_stOptionRecupererFunc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_				eFuncId = M_eFuncIdInterpret(p_stTree-1);
	long lValue;

	switch (eFuncId)
	{
	case eFunc_GetMusicVolume:
		lValue = SND_fn_lGetVolumeLineSound(g_lSoundVolumeLineMusic);
		break;

	case eFunc_GetSfxVolume:
		lValue = SND_fn_lGetVolumeLineSound(g_lSoundVolumeLineSound);

		break;

	default :
		M_AIFatalError(E_uwAIFatalNotValidFunction);
		return(p_stTree);
		break;
	}

	M_Full_GetSetParam_Integer (p_stValue, lValue);
	return(p_stTree);

}

/* 0x0047ABF0 */
tdstNodeInterpret *__cdecl fn_p_stOptionSlotIsValid(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long lValue;

    M_EvalNextParameter(p_stValue);
    lValue = M_GetSetParam_lValue(p_stValue);

	M_Full_GetSetParam_Integer (p_stValue, (long)GAM_fn_bIsSlotValid((short)lValue));
	return(p_stTree);
}

/* 0x0047AC30 */
tdstNodeInterpret *__cdecl fn_p_stGetNbAvailableResolution(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, GLI_fn_lGetNumberOfDisplayModes());

    return(p_stTree);
}

/* 0x0047AC50 */
tdstNodeInterpret *__cdecl fn_p_stGetCurrentResolution(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, GLI_fn_lGetCurrentDisplayMode());

    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSaveCurrentResolution(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, GLI_fn_iSaveCurrentDisplayMode());

    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stIsDisplayModeAvailable(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_EvalNextParameter(p_stValue);
    M_Full_GetSetParam_Integer(p_stValue, GLI_lIsDisplayModeAvailable(M_GetSetParam_lValue(p_stValue)));

    return(p_stTree);
}

/* 0x0047ACD0 */
tdstNodeInterpret *__cdecl fn_p_stGetNameResolution(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long	lValue;
	static char	szName[60];

    M_EvalNextParameter(p_stValue);
    lValue = M_GetSetParam_lValue(p_stValue);

    GLI_fn_lGetDisplayModeDescription(lValue, szName);
    M_Full_GetSetParam_String(p_stValue, szName);

    return(p_stTree);
}

/* 0x0047AD10 */
tdstNodeInterpret *__cdecl fn_p_stGetBrightness(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, GLI_fn_lGetBrightness());
    return(p_stTree);
}

/* 0x0047AD30 */
tdstNodeInterpret *__cdecl fn_p_stGetNbSlotsAvailable(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    long lValue;

    M_EvalNextParameter(p_stValue);
    lValue = M_GetSetParam_lValue(p_stValue);

    M_Full_GetSetParam_Integer(p_stValue, (long)fn_lGetNbAvailableSlots());

    return(p_stTree);
}

/* 0x0047AD60 */
tdstNodeInterpret *__cdecl fn_p_stGetVideoOptions(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, 1);

    return(p_stTree);
}
tdstNodeInterpret *__cdecl fn_p_stGetMSSoundValues(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    HIE_tdxHandleToSuperObject	hPerso;
    enum tdeFuncId_				eFuncId = M_eFuncIdInterpret(p_stTree-1);
    MS_tdxHandleToMSSound		hMSSound;
    unsigned long				ulValue = 0;
    SndReal						xSndValue;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hPerso);

    hMSSound = M_GetMSHandle(hPerso, MSSound);

    if (hMSSound)
    {
        switch (eFuncId)
        {
        case eFunc_GetSaturationDistance:
            xSndValue = fn_xMSSoundGetSaturationDistance(hMSSound);
            ulValue = M_RealToIntSnd(xSndValue);
            break;
        case eFunc_GetBackgroundDistance:
            xSndValue = fn_xMSSoundGetBackGroundDistance(hMSSound);
            ulValue = M_RealToIntSnd(xSndValue);
            break;
        default:
            M_AIFatalError(E_uwAIFatalNotValidFunction);
            break;
        }
    }

    M_Full_GetSetParam_Integer(p_stValue, ulValue);

    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stGetStdGameLimit(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	HIE_tdxHandleToSuperObject	hPerso;
	enum tdeFuncId_				eFuncId = M_eFuncIdInterpret(p_stTree-1);
	MS_tdxHandleToStandardGame	hStdGame;
	unsigned long				ulValue = 0;

   fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hPerso);

	hStdGame = M_GetMSHandle(hPerso,StandardGame);

	if(hStdGame)
	{
		switch (eFuncId)
		{
		case eFunc_GetTooFarLimit:
			ulValue = fn_ucStandardGameGetTooFarLimit(hStdGame);
			break;
		case eFunc_GetTransparencyZoneMin:
			ulValue = fn_ucStandardGameGetTransparencyZoneMin(hStdGame);
			break;
		case eFunc_GetTransparencyZoneMax:
			ulValue = fn_ucStandardGameGetTransparencyZoneMax(hStdGame);
			break;
		default:
			M_AIFatalError(E_uwAIFatalNotValidFunction);
			break;
		}
	}

	M_Full_GetSetParam_Integer(p_stValue,ulValue);

	return(p_stTree);
}

#include "MMG/Specif/PC_SNAReloc.h"
#include "AI/Specif/PC_Procedur.h"

/* Copy protection removed: the code a DsgVar array holds is not executed. The function yields 0,
   as it does when the array holds no code. */
tdstNodeInterpret *__cdecl fn_p_ExecuteVariable(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    AI_tdstMind       *v1;
    unsigned long      v4;

    AI_fn_vSetProtectionActor(p_SuperObjPerso);
    if (M_eFuncIdInterpret(p_stTree-1) == 0x111)
    {
        M_vEvalNextVarId(v1, v4);
        p_stTree = fn_p_stSkipThisArgument(p_stTree);
        p_stTree = fn_p_stSkipThisArgument(p_stTree);
    }
    M_Full_GetSetParam_Integer(p_stValue, 0);
    return p_stTree;
}

/* 0x0047B0E0 */
static __inline unsigned long AI_PC_fn_ulProtectKey(unsigned long ulSeed)
{
    ulSeed ^= 0x075bd924u;
    return ulSeed * 0xbc8fu + (ulSeed / 0xadc8u) * 0x80000001u;
}

tdstNodeInterpret *__cdecl fn_p_stComputeProtectKey(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);
    HIE_tdstSuperObject  *hNewSuperObjPerso;
    unsigned long         ulKey = 0;
    tdstGetSetParam    stParam;

    fn_vGetUltraOperatorPerso(
        fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);
    AI_fn_vSetProtectionActor(p_SuperObjPerso);

    M_EvalNextParameter(&stParam);

    if (eFuncId == eFunc_ComputeProtectKey)
        ulKey = AI_PC_fn_ulProtectKey((unsigned long)M_GetSetParam_lValue(&stParam));

    M_Full_GetSetParam_Integer(p_stValue, ulKey);
    return p_stTree;
}

/* 0x0047B170 */
tdstNodeInterpret *__cdecl fn_p_stComputeXor(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam       stParam1, stParam2;
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);
    unsigned long         ulResult = 0;
    unsigned long         ulValue1;

    AI_fn_vSetProtectionActor(p_SuperObjPerso);

    M_EvalNextParameter(&stParam1);
    ulValue1 = (unsigned long)M_GetSetParam_lValue(&stParam1);
    if (eFuncId == eFunc_GetMemoryValue)
    {
    }
    else
    {
        M_EvalNextParameter(&stParam2);
        switch (eFuncId)
        {
        case eFunc_Xor:         ulResult = ulValue1 ^ (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case AI_PC_C_And:       ulResult = ulValue1 & (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case AI_PC_C_Or:        ulResult = ulValue1 | (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case eFunc_DivUnsigned: ulResult = ulValue1 / (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case eFunc_MulUnsigned: ulResult = ulValue1 * (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case eFunc_AddUnsigned: ulResult = ulValue1 + (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        case eFunc_SubUnsigned: ulResult = ulValue1 - (unsigned long)M_GetSetParam_lValue(&stParam2); break;
        }
    }

    M_GetSetParam_lValue(p_stValue) = (long)ulResult;
    M_GetSetParam_Type(p_stValue) = E_vt_PositiveInteger;
    return p_stTree;
}

/* 0x0047B340 */
tdstNodeInterpret *__cdecl fn_p_stComputeNot(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam    stParam;

    AI_fn_vSetProtectionActor(p_SuperObjPerso);

    M_EvalNextParameter(&stParam);
    M_GetSetParam_lValue(p_stValue) = (long)~(unsigned long)M_GetSetParam_lValue(&stParam);
    M_GetSetParam_Type(p_stValue) = E_vt_PositiveInteger;
    return p_stTree;
}

/* 0x0047B480 */
tdstNodeInterpret *__cdecl fn_p_stDistanceToPersoCenter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_					eFuncId=M_eFuncIdInterpret(p_stTree-1);
	GEO_tdxHandleToBoundingSphere	hBoundingSphere1,hBoundingSphere2;
	MTH3D_tdstVector				stCenter1, *p_stCenter1;
	MTH3D_tdstVector				stCenter2, *p_stCenter2;
	MTH3D_tdstVector				stVect;
	HIE_tdxHandleToSuperObject		p_SuperObjTarget;
	MTH3D_tdstVector				stGlobalCenter1,stGlobalCenter2;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(p_stValue);
	p_SuperObjTarget=M_GetSetParam_p_stSupObjValue(p_stValue);

	SAF_M_AssertWithMsg(p_SuperObjTarget, "l'acteur specifie est nul");

	hBoundingSphere1 = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(p_SuperObjTarget);
	hBoundingSphere2 = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(hNewSuperObjPerso);

	if (hBoundingSphere1)
	{

		p_stCenter1 = &stCenter1;
		MTH3D_M_vMulMatrixVector(&stGlobalCenter1, &HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjTarget)->stRotationMatrixPriv, &(hBoundingSphere1->stCenterPoint));
		MTH3D_M_vAddVector (p_stCenter1,&stGlobalCenter1,POS_fn_vGetTranslationVectorReadOnly(p_SuperObjTarget->hGlobalMatrix));
	}
	else
		p_stCenter1 = POS_fn_vGetTranslationVectorReadOnly(p_SuperObjTarget->hGlobalMatrix);

	if (hBoundingSphere2)
	{

		p_stCenter2 = &stCenter2;
		MTH3D_M_vMulMatrixVector(&stGlobalCenter2, &HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso)->stRotationMatrixPriv, &(hBoundingSphere2->stCenterPoint));
		MTH3D_M_vAddVector (p_stCenter2,&stGlobalCenter2,POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix));
	}
	else
		p_stCenter2 = POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix);

	MTH3D_M_vSubVector(&stVect,p_stCenter1,p_stCenter2);

	M_Full_GetSetParam_Float(p_stValue, MTH3D_M_xQuickNormVector(&stVect));
	return(p_stTree);
}

/* 0x0047B6C0 */
tdstNodeInterpret *__cdecl fn_p_stDistanceToPerso(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_       eFuncId=M_eFuncIdInterpret(p_stTree-1);
    MTH3D_tdstVector      stVect;
    HIE_tdstSuperObject  *p_SuperObjTarget;
    MTH3D_tdstVector     *p_stTargetPos, *p_stPersoPos;

    HIE_tdstSuperObject  *hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

    M_EvalNextParameter(p_stValue);

    if (M_GetSetParam_xValue(p_stValue)==0)
    {

        M_Full_GetSetParam_Float(p_stValue, MTH_C_InfinitPlus);
        return(p_stTree);
    }

    p_SuperObjTarget=M_GetSetParam_p_stSupObjValue(p_stValue);

    p_stTargetPos=POS_fn_vGetTranslationVectorReadOnly(p_SuperObjTarget->hGlobalMatrix);
    p_stPersoPos=POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix);
    MTH3D_M_vSubVector(&stVect, p_stTargetPos, p_stPersoPos);
    M_Full_GetSetParam_Float(p_stValue, MTH3D_M_xQuickNormVector(&stVect));
    return(p_stTree);
}

/* 0x0047B7D0 */
tdstNodeInterpret *__cdecl fn_p_stGetPersoAbsolutePosition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	enum tdeFuncId_					eFuncId=M_eFuncIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_Full_GetSetParam_p_stVertex(p_stValue,POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix));
	return(p_stTree);
}

/* 0x0047B830 */
tdstNodeInterpret *__cdecl fn_p_stGetMyAbsolutePosition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

    M_Full_GetSetParam_p_stVertex(p_stValue, POS_fn_vGetTranslationVectorReadOnly(p_SuperObjPerso->hGlobalMatrix));
    return(p_stTree);
}

/* 0x0047B860 */
tdstNodeInterpret *__cdecl fn_p_stGetWpAbsolutePosition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	WP_tdhWayPoint		hWP;

	M_EvalNextParameter(p_stValue);
	hWP = M_GetSetParam_WayPointValue(p_stValue);

  SAF_M_AssertWithMsg(hWP != WP_C_hWayPointInvalid, "Waypoint non valide specifie ");

	if ( hWP != WP_C_hWayPointInvalid )
	{
		if (hWP->m_hSuperObject)
		{

			WP_fnv_WayPoint_ComputeLocation(hWP, &M_GetSetParam_stVertexValue(p_stValue));

			M_GetSetParam_Type(p_stValue) = E_vt_Vector;
		}
		else

		{
			M_Full_GetSetParam_p_stVertex(p_stValue,&(hWP->m_stVertex));
		}
	}
	else
	{
		MTH3D_M_vNullVector(&M_GetSetParam_stVertexValue(p_stValue))
		M_GetSetParam_Type(p_stValue) = E_vt_Vector;
	}
	return p_stTree;
}

/* 0x0047B8D0 */
tdstNodeInterpret *__cdecl fn_p_stDistanceFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	unsigned char	ucFlags;
	MTH_tdxReal		xReal = MTH_C_ZERO;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch (eFuncId)
	{

	case eFunc_GetPersoAbsolutePosition:
		{
			MTH3D_tdstVector stVector;

			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso), &stVector);
			M_Full_GetSetParam_p_stVertex(p_stValue,&stVector);
			return(p_stTree);
			break;
		}

	case eFunc_GetAngleAroundZToPerso:
		{
			MTH3D_tdstVector stVector1,stVector2;
			MTH_tdxReal xAngleEnd,xAngleStart,xDeltaAngle;
			HIE_tdxHandleToSuperObject  hAimedPerso;

			M_EvalNextParameter(p_stValue);
			hAimedPerso=M_GetSetParam_p_stSupObjValue(p_stValue);

			SAF_M_AssertWithMsg(hAimedPerso, "l'acteur specifie est nul");

			MTH3D_M_vSetVectorElements(&stVector1,MTH_C_ZERO,MTH_C_MinusONE,MTH_C_ZERO);

			POS_fn_vMulMatrixVector(&stVector1,HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),&stVector1);
			xAngleStart=fn_xComputeDirectionAngle(&stVector1);
			xAngleStart=fn_xRealModuloAround(MTH_C_ZERO,MTH_C_2Pi,xAngleStart);

			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),&stVector1);
			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hAimedPerso),&stVector2);
			MTH3D_M_vSubVector(&stVector2, &stVector2, &stVector1);
			xAngleEnd=fn_xComputeDirectionAngle(&stVector2);
			xAngleEnd=fn_xRealModuloAround(MTH_C_ZERO,MTH_C_2Pi,xAngleEnd);

			/* the retail compiler multiplies the unrounded difference (x87 stack, 53 bits) and
			 * rounds the angle once, at its store (0x47BAE1; docs/DEVIATIONS.md 87) */
			xDeltaAngle=MTH_M_xRadToDeg(fn_dComputeBestEcartDirectionAngle(xAngleStart,xAngleEnd));

			M_Full_GetSetParam_Float(p_stValue, xDeltaAngle);
			return(p_stTree);
			break;
		}
	case eFunc_DistanceToWP:
		{
			M_EvalNextParameter(p_stValue);
			xReal=fn_xDistanceBetweenPersoAndWP(hNewSuperObjPerso, M_GetSetParam_WayPointValue(p_stValue));
			M_Full_GetSetParam_Float(p_stValue, xReal);
			return(p_stTree);
			break;
		}
	default :
		{
			HIE_tdxHandleToSuperObject	p_SuperObjTarget;
			M_EvalNextParameter(p_stValue);
			p_SuperObjTarget=M_GetSetParam_p_stSupObjValue(p_stValue);
			SAF_M_AssertWithMsg(p_SuperObjTarget, "l'acteur specifie est nul");
			switch (eFuncId)
			{

			case eFunc_DistanceXToPerso			: ucFlags=C_DISTANCE_X	 | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceYToPerso			: ucFlags=C_DISTANCE_Y   | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceZToPerso			: ucFlags=C_DISTANCE_Z   | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceXYToPerso		: ucFlags=C_DISTANCE_XY  | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceXZToPerso		: ucFlags=C_DISTANCE_XZ  | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceYZToPerso		: ucFlags=C_DISTANCE_YZ  | DISTANCE_TO_ORIGIN; break;
			case eFunc_DistanceXToPersoCenter   : ucFlags=C_DISTANCE_X   | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			case eFunc_DistanceYToPersoCenter   : ucFlags=C_DISTANCE_Y   | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			case eFunc_DistanceZToPersoCenter   : ucFlags=C_DISTANCE_Z   | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			case eFunc_DistanceXYToPersoCenter  : ucFlags=C_DISTANCE_XY  | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			case eFunc_DistanceXZToPersoCenter  : ucFlags=C_DISTANCE_XZ  | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			case eFunc_DistanceYZToPersoCenter  : ucFlags=C_DISTANCE_YZ  | DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME; break;
			default								: ucFlags = 0; break;
			}
			xReal=fn_xExtendedDistanceBetweenPerso(hNewSuperObjPerso,p_SuperObjTarget,ucFlags);
			M_Full_GetSetParam_Float(p_stValue, xReal);
			return(p_stTree);
			break;
		}
	}
}

/* 0x0047BB70 */
tdstNodeInterpret *__cdecl fn_p_stMathTernarReal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);
	MTH_tdxReal		x1, x2, xRet;
  ACP_tdxBool bTestResult;

	M_EvalNextParameter(p_stValue);

  if ( eFuncId == eFunc_TernOp )
  {
	  bTestResult = M_GetSetParam_lValue(p_stValue);
  }
  else
  {
  	x1 = M_ReturnParam_xValue(p_stValue);
	  M_EvalNextParameter(p_stValue);
	  x2 = M_ReturnParam_xValue(p_stValue);

	  switch ( eFuncId )
	  {
	  case eFunc_TernInf:
		  bTestResult = MTH_M_bLess(x1, x2);
		  break;

	  case eFunc_TernSup:
		  bTestResult = MTH_M_bGreater(x1, x2);
		  break;

	  case eFunc_TernInfEq:
		  bTestResult = MTH_M_bLessEqual(x1, x2);
		  break;

	  case eFunc_TernSupEq:
		  bTestResult = MTH_M_bGreaterEqual(x1, x2);
		  break;

	  case eFunc_TernEq:
		  bTestResult = MTH_M_bEqual(x1, x2);
		  break;

	  default:
      bTestResult = FALSE;
  	  break;
	  }
  }

  if ( bTestResult )
  {

  	M_EvalNextParameter(p_stValue);
    xRet = M_ReturnParam_xValue(p_stValue);

    p_stTree = fn_p_stSkipThisArgument(p_stTree);
  }
  else
  {

    p_stTree = fn_p_stSkipThisArgument(p_stTree);

  	M_EvalNextParameter(p_stValue);
    xRet = M_ReturnParam_xValue(p_stValue);
  }

  M_Full_GetSetParam_Float(p_stValue,xRet);
	return(p_stTree);
}

/* 0x0047BCE0 */
tdstNodeInterpret *__cdecl fn_p_stMathFunctionInt(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	long			lFirstValue=0;

	M_EvalNextParameter(p_stValue);
	lFirstValue=M_ReturnParam_lValue(p_stValue);

	switch(eFuncId)
	{
	case eFunc_Int:
		break;

	case eFunc_RandomInt:
		{
			long lMax;
			M_EvalNextParameter(p_stValue);
			lMax=M_ReturnParam_lValue(p_stValue);

			lFirstValue=RND_fn_lGetLongRandomValue(0,lFirstValue,lMax);
		}
		break;
	default:
		M_Full_GetSetParam_Integer(p_stValue,lFirstValue);
		return(p_stTree);
		break;
	}
	M_Full_GetSetParam_Integer(p_stValue,lFirstValue);
	return(p_stTree);
}

/* 0x0047BD70 */
tdstNodeInterpret *__cdecl fn_p_stMathAbsoluteValue(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	MTH_tdxReal xAbs;

	M_EvalNextParameter(p_stValue);

  xAbs = M_ReturnParam_xValue(p_stValue);

	M_Full_GetSetParam_Float(p_stValue,MTH_M_xAbs(xAbs));
	return(p_stTree);
}

/* 0x0047BDC0 */
tdstNodeInterpret *__cdecl fn_p_stMathFunctionReal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_ eFuncId = M_eFuncIdInterpret(p_stTree-1);
    MTH_tdxReal xFirstReal;

    M_EvalNextParameter(p_stValue);
    xFirstReal = M_ReturnParam_xValue(p_stValue);

    switch (eFuncId)
    {
    case eFunc_Real:
        break;
    /* the retail compiler keeps the angle in radians on the x87 stack (53 bits) for fsin and
     * fcos: the result is rounded once, at its store (MTH/MTH_def.h; docs/DEVIATIONS.md 59) */
    case eFunc_Sinus:
        xFirstReal = (MTH_tdxReal)sin((double)xFirstReal * MTH_C_PiBy180);
        break;

    case eFunc_Cosinus:
        xFirstReal = (MTH_tdxReal)cos((double)xFirstReal * MTH_C_PiBy180);
        break;

    case eFunc_Square:
        xFirstReal = MTH_M_xSqr(xFirstReal);
        break;

    case eFunc_SquareRoot:
        xFirstReal = MTH_M_xQuickSqrt(xFirstReal);
        break;

    case eFunc_RandomReal:
        {
            MTH_tdxReal xMax;

            M_EvalNextParameter(p_stValue);
            xMax = M_ReturnParam_xValue(p_stValue);

            xFirstReal = RND_fn_xGetRealRandomValue(0, xFirstReal, xMax);
        }
        break;

    case eFunc_Sign:
        xFirstReal = MTH_M_bLessZero(xFirstReal)
            ? MTH_C_MinusONE
            : (MTH_M_bGreaterZero(xFirstReal) ? MTH_C_ONE : MTH_C_ZERO);
        break;

    case eFunc_Cube:
        /* the retail code keeps the square on the x87 stack (docs/DEVIATIONS.md 59) */
        xFirstReal = (MTH_tdxReal)( (double)xFirstReal * xFirstReal * xFirstReal );
        break;

    case eFunc_Modulo:
        {
            MTH_tdxReal xMin, xMax, xModulo;

            M_EvalNextParameter(p_stValue);
            xMin = M_ReturnParam_xValue(p_stValue);
            M_EvalNextParameter(p_stValue);
            xMax = M_ReturnParam_xValue(p_stValue);

            xModulo = MTH_M_xSub(xMax, xMin);

            while (MTH_M_bGreaterEqual(xFirstReal, xMax))
                xFirstReal = MTH_M_xSub(xFirstReal, xModulo);
            while (MTH_M_bLess(xFirstReal, xMin))
                xFirstReal = MTH_M_xAdd(xFirstReal, xModulo);
        }
        break;

    case eFunc_MinimumReal:
        {
            MTH_tdxReal xMax;

            M_EvalNextParameter(p_stValue);
            xMax = M_ReturnParam_xValue(p_stValue);

            xFirstReal = MTH_M_xMin(xFirstReal, xMax);
        }
        break;

    case eFunc_MaximumReal:
        {
            MTH_tdxReal xMax;

            M_EvalNextParameter(p_stValue);
            xMax = M_ReturnParam_xValue(p_stValue);
            xFirstReal = MTH_M_xMax(xFirstReal, xMax);
        }
        break;

    case eFunc_DegreeToRadian:
        xFirstReal = MTH_M_xDegToRad(xFirstReal);
        break;

    case eFunc_RadianToDegree:
        xFirstReal = MTH_M_xRadToDeg(xFirstReal);
        break;

    case eFunc_LimitRealInRange:
        {
            MTH_tdxReal xMin, xMax;

            M_EvalNextParameter(p_stValue);
            xMin = M_ReturnParam_xValue(p_stValue);
            if (MTH_M_bLess(xFirstReal, xMin))
            {
                xFirstReal = xMin;

                p_stTree = fn_p_stSkipThisArgument(p_stTree);
            }
            else
            {
                M_EvalNextParameter(p_stValue);
                xMax = M_ReturnParam_xValue(p_stValue);

                if (MTH_M_bGreater(xFirstReal, xMax))
                    xFirstReal = xMax;
            }
        }
        break;

    default:
        M_Full_GetSetParam_Float(p_stValue, xFirstReal);
        return (p_stTree);
        break;
    }
    M_Full_GetSetParam_Float(p_stValue, xFirstReal);
    return (p_stTree);
}

/* 0x0047C1A0 */
tdstNodeInterpret *__cdecl fn_p_stLocalToGlobal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);
    MTH3D_tdstVector *p_stVector = &M_GetSetParam_stVertexValue(p_stValue);
    HIE_tdxHandleToSuperObject hNewSuperObjPerso;

    fn_vGetUltraOperatorPerso(
        fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);

    M_EvalNextParameter(p_stValue);
    MTH3D_M_vMulMatrixVector(p_stVector,
        &HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso)->stRotationMatrixPriv,
        p_stVector);
    return (p_stTree);
}

/* 0x0047C250 */
tdstNodeInterpret *__cdecl fn_p_stGlobalToLocal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);
    MTH3D_tdstVector *p_stVector = &M_GetSetParam_stVertexValue(p_stValue);
    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    MTH3D_tdstMatrix      stTransposedMatrix;

    fn_vGetUltraOperatorPerso(
        fn_ucGetFunctionUltraOperator(eFuncId), p_SuperObjPerso, &hNewSuperObjPerso);

    M_EvalNextParameter(p_stValue);

    MTH3D_M_vTranspMatrixWithoutBuffer(&stTransposedMatrix,
        &HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso)->stRotationMatrixPriv);
    MTH3D_M_vMulMatrixVector(p_stVector, &stTransposedMatrix, p_stVector);
    return (p_stTree);
}

/* 0x0047C350 */
tdstNodeInterpret *__cdecl fn_p_stVectorFunction(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_       eFuncId = M_eFuncIdInterpret(p_stTree-1);
    MTH3D_tdstVector     *p_stVector = &M_GetSetParam_stVertexValue(p_stValue);

    M_EvalNextParameter(p_stValue);

    switch ( eFuncId )
    {
    case eFunc_RotateVector:
        {

            MTH3D_tdstVector stRotated = *p_stVector;
            MTH3D_tdstMatrix stMatrix;
            MTH_tdxReal xAngle;

            M_EvalNextParameter(p_stValue);
            xAngle = M_ReturnParam_xValue(p_stValue);
            if ( !MTH_M_bIsNull(xAngle) )
            {

                M_EvalNextParameter(p_stValue);
                SAF_M_AssertWithMsg(!MTH3D_M_bIsNullVector(p_stVector), "l'axe de rotation ne peut etre indetermine!");
                /* the retail compiler keeps the angle in radians and its sine on the x87 stack
                 * (53 bits); each component of the scaled axis and the cosine are rounded at
                 * their store (MTH/MTH_def.h; docs/DEVIATIONS.md 53) */
                {
                    double dAngle = (double)xAngle * MTH_C_PiBy180 * MTH_M_xNeg(MTH_C_Inv2);
                    double dSin = sin(dAngle);

                    p_stVector->xX = (MTH_tdxReal)( p_stVector->xX * dSin );
                    p_stVector->xY = (MTH_tdxReal)( p_stVector->xY * dSin );
                    p_stVector->xZ = (MTH_tdxReal)( p_stVector->xZ * dSin );
                    POS_fn_vQuatToMat(&stMatrix,p_stVector->xX,p_stVector->xY,p_stVector->xZ,(MTH_tdxReal)cos(dAngle));
                }

                MTH3D_M_vMulMatrixVector(p_stVector, &stMatrix, &stRotated);
            }
            else
            {

                p_stTree = fn_p_stSkipThisArgument(p_stTree);

                M_Full_GetSetParam_p_stVertex(p_stValue, &stRotated);
            }
        }
        return p_stTree;
        break;

    case eFunc_TemporalVectorCombination:
    case eFunc_VectorCombination:
        {
            MTH_tdxReal xScalar, xTmp;
            MTH3D_tdstVector stVCurrent = *p_stVector;

            M_EvalNextParameter(p_stValue);
            xTmp = M_ReturnParam_xValue(p_stValue);

            /* 0x0047C350 */
            if ( (eFuncId == eFunc_VectorCombination) || MTH_M_bEqualZero(xTmp) )
                xScalar = xTmp;
            else
            {
                int iNbFrames = MTH_M_xRealToLong(
                    MTH_M_xAdd(
                        MTH_M_xDiv(
                            MTH_M_xLongToReal(M_ulGetUsefulDeltaTimeInMilliSeconds(g_stEngineStructure.stEngineTimer)),
                            MTH_M_xMul(M_xGetFrameLength(g_stEngineStructure.stEngineTimer), MTH_M_xLongToReal(1000))
                        ),
                        MTH_C_Inv2
                    )
                );

#if 0
                xScalar = xTmp;
                while (iNbFrames > 1)
                {
                    MTH3D_M_vLinearInterpolVector(p_stVector, p_stVector, &stV1, xScalar);
                    iNbFrames--;
                }
#else
                switch ( iNbFrames )
                {
                case 1:
                    xScalar = xTmp;
                    break;

                case 2:
                    xScalar = MTH_M_xMul(xTmp, xTmp);
                    break;

                case 3:
                    xScalar = MTH_M_xMul(MTH_M_xMul(xTmp, xTmp), xTmp);
                    break;

                case 4:
                    xTmp = MTH_M_xMul(xTmp, xTmp);
                    xScalar = MTH_M_xMul(xTmp, xTmp);
                    break;

                case 5:
                    xScalar = MTH_M_xMul(xTmp, xTmp);
                    xScalar = MTH_M_xMul(MTH_M_xMul(xScalar, xScalar), xTmp);
                    break;

                default:
                    /* 0x0047C55C */
                    xScalar = MTH_M_xMul(MTH_M_xMul(xTmp, xTmp), xTmp);
                    xScalar = MTH_M_xMul(xScalar, xScalar);
                    break;
                }
#endif
            }

            /* 0x0047C5CB */
            M_EvalNextParameter(p_stValue);
            MTH3D_M_vSubVector(&stVCurrent, &stVCurrent, p_stVector);
            MTH3D_M_vMulScalarVector(&stVCurrent, xScalar, &stVCurrent);
            MTH3D_M_vAddVector(p_stVector, &stVCurrent, p_stVector);
        }
        return p_stTree;
        break;

    case eFunc_VectorContribution:
        {

            MTH3D_tdstVector stProjectedVector = *p_stVector;

            M_EvalNextParameter(p_stValue);

            if ( !MTH3D_M_bIsNullVector(p_stVector) )
            {
                /* the retail compiler keeps the inverse norm, z of the normalized vector and the
                 * dot product (y term first) on the x87 stack (53 bits); x and y of the normalized
                 * vector are stored, each component of the result is rounded at its store
                 * (MTH/MTH_def.h; docs/DEVIATIONS.md 48) */
                double dInvNorm = 1.0 / sqrt( (double)p_stVector->xX * p_stVector->xX + (double)p_stVector->xY * p_stVector->xY
                                            + (double)p_stVector->xZ * p_stVector->xZ );
                MTH_tdxReal xNormX = (MTH_tdxReal)( p_stVector->xX * dInvNorm );
                MTH_tdxReal xNormY = (MTH_tdxReal)( p_stVector->xY * dInvNorm );
                double dNormZ = p_stVector->xZ * dInvNorm;
                double dDot = (double)stProjectedVector.xY * xNormY + (double)stProjectedVector.xX * xNormX
                            + stProjectedVector.xZ * dNormZ;

                p_stVector->xX = (MTH_tdxReal)( dDot * xNormX );
                p_stVector->xY = (MTH_tdxReal)( dDot * xNormY );
                p_stVector->xZ = (MTH_tdxReal)( dDot * dNormZ );

            }
            else
                *p_stVector = stProjectedVector;
        }
        return p_stTree;
        break;

    case eFunc_ScaledVector:
        {
            MTH3D_tdstVector stVertex;
            MTH_tdxReal xScalar;

            stVertex = *p_stVector;
            M_EvalNextParameter(p_stValue);
            xScalar = M_ReturnParam_xValue(p_stValue);
            MTH3D_M_vMulScalarVector(&stVertex, xScalar, &stVertex);
            M_Full_GetSetParam_p_stVertex(p_stValue, &stVertex);
        }
        return(p_stTree);
        break;

    case eFunc_GetVectorNorm:
        M_Full_GetSetParam_Float(p_stValue,MTH3D_M_xNormVector(p_stVector) );
        return(p_stTree);
        break;

#if 0

    case eFunc_GetScreenCoordinates:
        {

            MTH3D_tdstVector			stVertex, stSource, stDest;
            MTH_tdxReal 				xTrans, yTrans;
            GLD_tdstViewportAttributes	*p_stVpt;
            GLI_tdstCamera				*p_stCam;
            GLI_tdxValue 				xInterm ;

            stVertex.xX = -1;
            stVertex.xY = -1;
            stVertex.xZ = -1;

            p_stVpt = &g_stEngineStructure.stViewportAttr;

            p_stCam=(((GLI_tdstSpecificAttributesFor3D *)p_stVpt->p_vSpecificToXD)->p_stCam);
            POS_fn_vMulMatrixVertex( &stSource, &(p_stCam->stMatrix), p_stVector);

            if ( MTH_M_bGreaterEqual(stSource.xZ,p_stCam->xNear) )
            {
                stDest.xZ = MTH_M_xInv(stSource.xZ) ;
                xInterm = MTH_M_xMul(p_stCam -> xScreen , stDest.xZ );

                xTrans = GLI_M_Mul( GLI_M_LongToValue( g_stEngineStructure.stViewportAttr.dwWidth ), MTH_C_Inv2 );
                yTrans = GLI_M_Mul( GLI_M_LongToValue( g_stEngineStructure.stViewportAttr.dwHeight), MTH_C_Inv2 );

                stDest.xX = MTH_M_xAdd(xTrans, MTH_M_xMul(MTH_M_xMul(stSource.xX,p_stCam -> stScale . xX), xInterm)) ;
                stDest.xY = MTH_M_xAdd(yTrans, MTH_M_xMul(MTH_M_xMul(stSource.xY,p_stCam -> stScale . xY), xInterm)) ;

                stVertex.xX = MTH_M_xMul(stDest.xX, MTH_M_xFloatToReal(1000.0f / (float)g_stEngineStructure.stViewportAttr.dwWidth));
                stVertex.xY = MTH_M_xMul(stDest.xY, MTH_M_xFloatToReal(1000.0f / (float)g_stEngineStructure.stViewportAttr.dwHeight));
                stVertex.xZ = MTH_C_ZERO;

                if (MTH_M_bGreater(stVertex.xX,MTH_M_xFloatToReal(1000)))
                    stVertex.xX = MTH_M_xFloatToReal(-1);

                if (MTH_M_bGreater(stVertex.xY,MTH_M_xFloatToReal(1000)))
                    stVertex.xY = MTH_M_xFloatToReal(-1);
            }

            M_Full_GetSetParam_p_stVertex(p_stValue, &stVertex);
        }

        return(p_stTree);
        break;
#endif
    default:
        break;
    }
    return(p_stTree);
}

/* 0x0047C810 */
tdstNodeInterpret *__cdecl fn_p_stRealFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	MTH_tdxReal xValue1, xValue2, xCoeff, xResult;
	int iNbFrames;

	M_EvalNextParameter(p_stValue);
	xValue1 = M_ReturnParam_xValue (p_stValue);

	M_EvalNextParameter(p_stValue);
	xCoeff = M_ReturnParam_xValue (p_stValue);

	M_EvalNextParameter(p_stValue);
	xValue2 = M_ReturnParam_xValue (p_stValue);

	SAF_M_AssertWithMsg(MTH_M_bGreaterEqualZero(xCoeff) && MTH_M_bLessEqual(xCoeff, MTH_C_ONE), "the scalar value must be between 0 and 1 inclusive");

	iNbFrames = MTH_M_xRealToLong(
		MTH_M_xAdd(
			MTH_M_xDiv(
				MTH_M_xLongToReal(M_ulGetUsefulDeltaTimeInMilliSeconds(g_stEngineStructure.stEngineTimer)),
				MTH_M_xMul(M_xGetFrameLength(g_stEngineStructure.stEngineTimer), MTH_M_xLongToReal(1000))
		),
			MTH_C_Inv2
		)
	);

    /* the retail compiler keeps the power of the coefficient, the difference and the product on
     * the x87 stack (53 bits) and rounds the result once at its store (MTH/MTH_def.h;
     * docs/DEVIATIONS.md 48) */
    {
        double dPow, dTmp;

        switch (iNbFrames)
        {
        case 1:  dPow = xCoeff;                                    break;
        case 2:  dPow = (double)xCoeff * xCoeff;                   break;
        case 3:  dPow = (double)xCoeff * xCoeff * xCoeff;          break;
        case 4:  dTmp = (double)xCoeff * xCoeff; dPow = dTmp * dTmp;          break;
        case 5:  dTmp = (double)xCoeff * xCoeff; dPow = dTmp * dTmp * xCoeff; break;
        default: dTmp = (double)xCoeff * xCoeff * xCoeff; dPow = dTmp * dTmp; break;
        }

        xResult = (float)( ((double)xValue1 - xValue2) * dPow + xValue2 );
    }
	M_Full_GetSetParam_Float ( p_stValue, xResult );
	return p_stTree;
}

/* 0x0047C940 */
tdstNodeInterpret *__cdecl fn_p_stHitPointsAndHitPointsMaxFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	tdstEngineObject *p_stObject;
	long lValue=0;

	M_EvalNextParameter(p_stValue);
	p_stObject= M_GetSetParam_p_stEngineObjValue(p_stValue);

	switch(eFuncId)
	{
	case eFunc_GetHitPoints:
		lValue=(long) fn_ucGetHitPoints(p_stObject);
		break;

	case eFunc_AddAndGetHitPoints:
		M_EvalNextParameter(p_stValue);
		fn_vAddHitPoints(p_stObject, (unsigned char) M_ReturnParam_lValue(p_stValue));
		lValue=(long) fn_ucGetHitPoints(p_stObject);
		break;

	case eFunc_SubAndGetHitPoints:
		M_EvalNextParameter(p_stValue);
		lValue=(long) fn_ucSubHitPoints(p_stObject, (unsigned char) M_ReturnParam_lValue(p_stValue));
		break;

	case eFunc_GetHitPointsMax:
		lValue=(long) fn_ucGetHitPointsMax(p_stObject);
		break;

	case eFunc_AddAndGetHitPointsMax:
		M_EvalNextParameter(p_stValue);
		fn_vAddHitPointsMax(p_stObject, (unsigned char) M_ReturnParam_lValue(p_stValue));
		lValue=(long) fn_ucGetHitPointsMax(p_stObject);
		break;

	case eFunc_SubAndGetHitPointsMax:
		M_EvalNextParameter(p_stValue);
		lValue=(long) fn_ucSubHitPointsMax(p_stObject, (unsigned char) M_ReturnParam_lValue(p_stValue));
		break;

	default:
		lValue=0;
		break;
	}
	M_Full_GetSetParam_Integer(p_stValue, lValue );
	return(p_stTree);
}

/* 0x0047CAF0 */
tdstNodeInterpret *__cdecl fn_p_stTimeFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
    unsigned long ulCurrentTime=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;

	switch(eFuncId)
	{
	case eFunc_GetTime:
		break;

	case eFunc_GetElapsedTime:
		{
			unsigned long ulSavedTime;

			M_EvalNextParameter(p_stValue);
			ulSavedTime=M_GetSetParam_ulTimeValue(p_stValue);
			if (ulCurrentTime>=ulSavedTime)
			{
				ulCurrentTime-=ulSavedTime;
			}
			else
			{
				ulCurrentTime = (unsigned long)(-(long)(ulCurrentTime-ulSavedTime));
			}
		}
		break;
	default:
		break;
	}
	M_Full_GetSetParam_Time(p_stValue, ulCurrentTime );
	return(p_stTree);
}

/* 0x0047CB40 */
tdstNodeInterpret *__cdecl fn_p_stListFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstList *p_stList;
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);

	M_EvalNextParameter(p_stValue);
	p_stList=(tdstList *) M_GetSetParam_Dsg_List(p_stValue);

	switch(eFuncId)
	{
	case eFunc_GivePersoInList :
		M_EvalNextParameter(p_stValue);
		M_Full_GetSetParam_Perso(p_stValue, fn_p_stGetPersoInList(p_stList, (unsigned char) M_GetSetParam_lValue(p_stValue)) );
		return(p_stTree);
		break;

	case eFunc_ListSize :
		M_Full_GetSetParam_Integer(p_stValue, (long)M_ucNbEltInList(p_stList) );
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x0047CBF0 */
tdstNodeInterpret *__cdecl fn_p_stInputFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	M_EvalNextParameter(p_stValue);
	M_Full_GetSetParam_Integer(p_stValue,(IPT_fn_lGetAnalogicValue((IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(p_stValue))));
	return(p_stTree);
}
tdstNodeInterpret *__cdecl fn_p_stMiscFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	switch(eFuncId)
	{
	case eFunc_GetSubMapId:
		M_Full_GetSetParam_Integer(p_stValue, GAM_M_GetSubMap(fn_lGetSubMapNumber()));
		return p_stTree;
		break;

  case eFunc_GetGlobalCounter:
		M_Full_GetSetParam_Integer(p_stValue, g_stEngineStructure.ucLevelGlobalCounter);
    return p_stTree;
    break;

  case eFunc_CountGeneratedObjects:
    {
      long lNbAlways;

			M_EvalNextParameter(p_stValue);

      lNbAlways = fn_ulGetNumberOfAlwaysBelongingToMe(M_GetSetParam_p_stSupObjValue(p_stValue));

			M_Full_GetSetParam_Integer(p_stValue, lNbAlways);
    }
		return p_stTree;
		break;

	case eFunc_CastIntegerToChannel:

		M_EvalNextParameter(p_stValue);

		M_GetSetParam_Type(p_stValue) = E_vt_Module;
		return p_stTree;
		break;

	case eFunc_GenerateObject:
		{
			tdstEngineObject *p_stEngineObject=NULL;
			HIE_tdxHandleToSuperObject p_SuperObjPersoGenerated=NULL;
			MTH3D_tdstVector *p_stVertex;

			M_EvalNextParameter(p_stValue);
			p_stEngineObject=M_GetSetParam_p_stEngineObjValue(p_stValue);

			M_EvalNextParameter(p_stValue);
			p_stVertex = &M_GetSetParam_stVertexValue(p_stValue);

			if (p_stEngineObject!= NULL)
			{
				if (fn_ucIsAnAlwaysModel(p_stEngineObject))
				{
					POS_tdstCompletePosition stMatrix;
					tdObjectType otObjectModelType = M_ObjectGetModelType(p_stEngineObject);

					POS_fn_vSetIdentityMatrix(&stMatrix);
					POS_fn_vSetTranslationVector(&stMatrix,p_stVertex);

					p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, p_SuperObjPerso, 0, &stMatrix);
				}
			}
      M_Full_GetSetParam_Perso(p_stValue, p_SuperObjPersoGenerated);
		}
		return p_stTree;
		break;

	default:
		return(p_stTree);
		break;
	}
}
tdstNodeInterpret *__cdecl fn_p_stGameMaterialFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	GMT_tdxHandleToGameMaterial	hGameMaterial=GMT_C_ulInvalidHandle;
	DNM_tdstReport *p_stDynamReport;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch ( eFuncId )
	{
	case eFunc_GetLastTraversedMaterialType:
	case eFunc_GetLastTraversedMaterial:
		{
			MS_tdxHandleToBrain hBrain;

			if( (hBrain = M_GetMSHandle(hNewSuperObjPerso,Brain)) != 0 )
			{

				hGameMaterial = M_hGetLastCollidedGoThroughMaterialOfBrain(hBrain);
				if ( GMT_fn_b_ulIsValid(hGameMaterial) )
				{

					if ( eFuncId == eFunc_GetLastTraversedMaterialType )
					{

						GMT_tdxHandleToCollideMaterial hMaterialCollide = GMT_fn_hGetCollideMaterial(hGameMaterial);
						GMT_tdxMask xMask = (GMT_tdxMask) 0;
						if ( hMaterialCollide != GMT_C_InvalidCollideMaterial )
							xMask = GMT_fn_hGetCollideMaterialIdentifier(hMaterialCollide);

						M_Full_GetSetParam_Mask(p_stValue,xMask);
					}
				}
				else
					M_Full_GetSetParam_Mask(p_stValue,0);
			}
		}
		return p_stTree;
		break;

	case eFunc_GetCurrentCollidedGMT:
		if ((p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso)) != NULL)
			hGameMaterial=DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetGround(p_stDynamReport));
		break;
	default:
		break;
	}

	M_Full_GetSetParam_hGameMaterial(p_stValue,hGameMaterial);
	return(p_stTree);
}

/* 0x0047CF90 */
tdstNodeInterpret *__cdecl fn_p_stVisualGameMaterialFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	GMT_tdxHandleToGameMaterial		hGameMaterial;
	ACP_tdxHandleOfMaterial			hVisualMaterial=NULL;
	MTH_tdxReal xValue=MTH_C_ZERO;
	GEO_tdstColor stColor;
	long lValue;
	MTH_tdxReal fU,fV;

	M_EvalNextParameter(p_stValue);
	hGameMaterial=M_GetSetParam_hGameMaterial(p_stValue);
	if (GMT_fn_b_ulIsValid(hGameMaterial))
	{
		hVisualMaterial=GMT_fn_hGetVisualMaterial(hGameMaterial);
		if (hVisualMaterial!=NULL)
		{
			switch(eFuncId)
			{
			case eFunc_GetVisualGMTColor:
				GLI_xGetMaterialColor(hVisualMaterial,&stColor);
				fn_vConvertColorToParam(&stColor,p_stValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTSpecularCoef:
				GLI_xGetMaterialSpecularCoef(hVisualMaterial,&lValue,&stColor);
				fn_vConvertColorToParam(&stColor,p_stValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTSpecularExponent:
				GLI_xGetMaterialSpecularCoef(hVisualMaterial,&lValue,&stColor);
				M_Full_GetSetParam_Integer(p_stValue,lValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTDiffuseCoef:
					GLI_xGetMaterialDiffuseCoef(hVisualMaterial,&stColor);
				fn_vConvertColorToParam(&stColor,p_stValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTAmbientCoef:
					GLI_xGetMaterialAmbientCoef(hVisualMaterial,&stColor);
				fn_vConvertColorToParam(&stColor,p_stValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTTextureScrollingCoefU:
				GLI_xGetMaterialTextureScrollingCoef(hVisualMaterial,  0,&lValue,&fU,&fV);
				xValue=MTH_M_xFloatToReal(fU);
				M_Full_GetSetParam_Float(p_stValue,xValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTTextureScrollingCoefV:
				GLI_xGetMaterialTextureScrollingCoef(hVisualMaterial,  0,&lValue,&fU,&fV);
				xValue=MTH_M_xFloatToReal(fV);
				M_Full_GetSetParam_Float(p_stValue,xValue);
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTFrame:
				M_Full_GetSetParam_Integer(p_stValue,GLI_lGetCurrentAnimatedTextureNumber(hVisualMaterial));
				return(p_stTree);
				break;

			case eFunc_GetVisualGMTNumberOfFrames:
				M_Full_GetSetParam_Integer(p_stValue,GLI_lGetMaterialNumberOfAnimatedTexture(hVisualMaterial));
				return(p_stTree);
				break;

			default:
				break;

			}
		}
	}
	M_Full_GetSetParam_Integer(p_stValue,0);
	return(p_stTree);
}

/* 0x0047D190 */
tdstNodeInterpret *__cdecl fn_p_stColorFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
	long lValue=0;
	long color1=0,color2=0;
	RGBAStruct rgba;

	RGBA_Color(rgba)=0;

	switch(eFuncId)
	{
	case eFunc_ColorRedGreenBlueAlpha:
		M_GetSetParam_lValue(p_stValue)=0;
		return(fn_p_stEvalRGBA(p_SuperObjPerso,p_stTree,p_stValue));
		break;

	case eFunc_ColorRedGreenBlue:
		M_GetSetParam_lValue(p_stValue)=0;
		return(fn_p_stEvalRGB(p_SuperObjPerso,p_stTree,p_stValue));
		break;

	case eFunc_AddColor:
		M_EvalNextParameter(p_stValue);	color1=M_GetSetParam_ColorValue(p_stValue);
		M_EvalNextParameter(p_stValue);	color2=M_GetSetParam_ColorValue(p_stValue);
		M_Full_GetSetParam_ColorValue(p_stValue,fn_lAddColor(color1,color2));
		return(p_stTree);
		break;

	case eFunc_AddRed:
		M_EvalNextParameter(p_stValue);	color1=M_GetSetParam_ColorValue(p_stValue);
		M_EvalNextParameter(p_stValue);
		RGBA_Red(rgba)=M_ReturnParam_lValue(p_stValue);	color2=RGBA_Color(rgba);
		M_Full_GetSetParam_ColorValue(p_stValue,fn_lAddColor(color1,color2));
		return(p_stTree);
		break;

	case eFunc_AddGreen:
		M_EvalNextParameter(p_stValue); color1=M_GetSetParam_ColorValue(p_stValue);
		M_EvalNextParameter(p_stValue);
		RGBA_Green(rgba)=M_ReturnParam_lValue(p_stValue); color2=RGBA_Color(rgba);
		M_Full_GetSetParam_ColorValue(p_stValue,fn_lAddColor(color1,color2));
		return(p_stTree);
		break;

	case eFunc_AddBlue:
		M_EvalNextParameter(p_stValue);	color1=M_GetSetParam_ColorValue(p_stValue);
		M_EvalNextParameter(p_stValue);
		RGBA_Blue(rgba)=M_ReturnParam_lValue(p_stValue); color2=RGBA_Color(rgba);
		M_Full_GetSetParam_ColorValue(p_stValue,fn_lAddColor(color1,color2));
		return(p_stTree);
		break;

	case eFunc_AddAlpha:
		M_EvalNextParameter(p_stValue);	color1=M_GetSetParam_ColorValue(p_stValue);
		M_EvalNextParameter(p_stValue);
		RGBA_Alpha(rgba)=M_ReturnParam_lValue(p_stValue); color2=RGBA_Color(rgba);
		M_Full_GetSetParam_ColorValue(p_stValue,fn_lAddColor(color1,color2));
		return(p_stTree);
		break;

	case eFunc_ColorRed:
		M_EvalNextParameter(p_stValue);
		lValue=M_GetSetParam_RedValue(p_stValue);
		break;

	case eFunc_ColorGreen:
		M_EvalNextParameter(p_stValue);
		lValue=M_GetSetParam_GreenValue(p_stValue);
		break;

	case eFunc_ColorBlue:
		M_EvalNextParameter(p_stValue);
		lValue=M_GetSetParam_BlueValue(p_stValue);
		break;

	case eFunc_ColorAlpha:
		M_EvalNextParameter(p_stValue);
		lValue=M_GetSetParam_AlphaValue(p_stValue);
		break;

	default:
		break;
	}

	if (lValue<0) lValue=0; else if (lValue>100) lValue=100;
	M_Full_GetSetParam_Integer(p_stValue,lValue);
	return(p_stTree);
}

/* 0x0047D440 */
tdstNodeInterpret *__cdecl fn_p_stEvalRGB(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	M_GetSetParam_AlphaValue(p_stValue)=0;

	p_stTree=fn_p_stEvalRed(p_SuperObjPerso,p_stTree,p_stValue);
	p_stTree=fn_p_stEvalGreen(p_SuperObjPerso,p_stTree,p_stValue);
	p_stTree=fn_p_stEvalBlue(p_SuperObjPerso,p_stTree,p_stValue);

	M_GetSetParam_Type(p_stValue)=E_vt_Color;
	return(p_stTree);
}

/* 0x0047D480 */
tdstNodeInterpret *__cdecl fn_p_stEvalRed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long lValue;
	p_stTree=fn_p_stEvalRedOrGreenOrBlueOrAlpha(p_SuperObjPerso,p_stTree,&lValue);
	M_GetSetParam_RedValue(p_stValue)=lValue;
	return(p_stTree);
}

/* 0x0047D4B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalRedOrGreenOrBlueOrAlpha(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *lValue)
{
	tdstGetSetParam stParam;

	M_EvalNextParameter(&stParam);
	*lValue=M_ReturnParam_lValue(&stParam);
	if (*lValue>100) *lValue=100;
	else if (*lValue<0) *lValue=0;
	return(p_stTree);
}

/* 0x0047D510 */
tdstNodeInterpret *__cdecl fn_p_stEvalGreen(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long lValue;
	p_stTree=fn_p_stEvalRedOrGreenOrBlueOrAlpha(p_SuperObjPerso,p_stTree,&lValue);
	M_GetSetParam_GreenValue(p_stValue)=lValue;
	return(p_stTree);
}

/* 0x0047D540 */
tdstNodeInterpret *__cdecl fn_p_stEvalBlue(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long lValue;
	p_stTree=fn_p_stEvalRedOrGreenOrBlueOrAlpha(p_SuperObjPerso,p_stTree,&lValue);
	M_GetSetParam_BlueValue(p_stValue)=lValue;
	return(p_stTree);
}

/* 0x0047D570 */
tdstNodeInterpret *__cdecl fn_p_stEvalRGBA(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	p_stTree=fn_p_stEvalRGB(p_SuperObjPerso, p_stTree,p_stValue);
	p_stTree=fn_p_stEvalAlpha(p_SuperObjPerso,p_stTree,p_stValue);
	return(p_stTree);
}

/* 0x0047D5A0 */
tdstNodeInterpret *__cdecl fn_p_stEvalAlpha(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	long lValue;
	p_stTree=fn_p_stEvalRedOrGreenOrBlueOrAlpha(p_SuperObjPerso,p_stTree,&lValue);
	M_GetSetParam_AlphaValue(p_stValue)=lValue;
	return(p_stTree);
}

/* 0x0047D5D0 */
long __cdecl fn_lAddColor(long color1, long color2)
{
    RGBAStruct c1;
    RGBAStruct c2;
    RGBAStruct c3;
    long r, g, b, a;

    RGBA_Color(c1) = color1;
    RGBA_Color(c2) = color2;

    r = RGBA_Red(c1)   + RGBA_Red(c2);
    g = RGBA_Green(c1) + RGBA_Blue(c2);
    b = RGBA_Blue(c1)  + RGBA_Green(c2);
    a = RGBA_Alpha(c1) + RGBA_Alpha(c2);

    if (r < 0) r = 0; else if (r > 100) r = 100;
    if (g < 0) g = 0; else if (g > 100) g = 100;
    if (b < 0) b = 0; else if (b > 100) b = 100;
    if (a < 0) a = 0; else if (a > 100) a = 100;

    RGBA_Red(c3)   = r;
    RGBA_Green(c3) = g;
    RGBA_Blue(c3)  = b;
    RGBA_Alpha(c3) = a;

    return (RGBA_Color(c3));
}

/* 0x0047D6A0 */
tdstNodeInterpret *__cdecl fn_p_st_SPO_GetDrawFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hSpo;
	long						lBit;
	long						lReturn = -1;

	M_EvalNextParameter(&stParam);
	hSpo=M_GetSetParam_SuperObjectValue(&stParam);
	M_EvalNextParameter(&stParam);
	lBit = M_GetSetParam_lValue(&stParam);

	if ( (hSpo != NULL) && (lBit >= 0) && (lBit <= 31 ) )
	{
		lReturn = (HIE_fn_lGetSuperObjectDrawMask( hSpo ) & (1 << lBit) ) ? 1 : 0;
	}

	M_Full_GetSetParam_Integer(p_stValue,lReturn );
	return(p_stTree);
}

/* 0x0047D710 */
tdstNodeInterpret *__cdecl fn_p_stGetFrameLength(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    M_Full_GetSetParam_Float(p_stValue, g_stEngineStructure.stEngineTimer.xFrameLength);
    return (p_stTree);
}

/* 0x0047D730 */
tdstNodeInterpret * __cdecl fn_p_stIsAValidSlotName(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstGetSetParam stParam;
    char              *pszString = NULL;
    char               a3_cName[4];
    char               a3_cDummyName[4];

    long               lIndex, lNumberOfSlots;
    long               i;
    long               lResult = 0;
    GAM_tdstSaveSlot  *p_stSlot;

    M_EvalNextParameter(&stParam);
    pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

    M_EvalNextParameter(&stParam);
    lIndex = M_GetSetParam_lValue(&stParam) - 1;

    M_EvalNextParameter(&stParam);
    lNumberOfSlots = M_GetSetParam_lValue(&stParam);

    while( *pszString++ == '/')
    {
         while( *pszString++ != ':' )
         {}
    }

    memcpy(&a3_cName[0],pszString-1,3);
    pszString = &a3_cName[0];

    pszString[3] = '\0';
    a3_cDummyName[3] = '\0';
    lNumberOfSlots = GAM_PC_g_lNbSaveSlots;
    strncpy(GAM_g_szSlotNameWork, a3_cName, 3);

    p_stSlot = GAM_PC_g_p_stSaveSlotHead;
    for (i=0; i < lNumberOfSlots; i++)
    {
        if ((i != lIndex) &&
            (strncmp(p_stSlot->szNameScore, pszString, 3) == 0))
        {
            lResult = i+1;
        }
        p_stSlot = p_stSlot->pNext;
    }

    M_Full_GetSetParam_Integer( p_stValue, lResult );

    return(p_stTree);
}

unsigned long g_bReInitAllDynamicActors = 0;    /* 0x004B9C10 */

tdstNodeInterpret *__cdecl fn_p_stSaveGameFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    enum tdeFuncId_ eFuncId=M_eFuncIdInterpret(p_stTree-1);
    ACP_tdxBool   bReturn = FALSE;

    /* 0x47d830 */
    switch (eFuncId)
    {
    case eFunc_SaveGame:
    case eFunc_LoadGame:
    case eFunc_EraseGame:
    case AI_PC_C_bSaveCurrentGameOptions:
        {
            long               lSlotId;


            tdstGetSetParam stParam;
            M_EvalNextParameter(&stParam);

            lSlotId = M_GetSetParam_lValue(&stParam);

            switch (eFuncId)
            {
            case eFunc_SaveGame:
                if (lSlotId == 0) { GAM_PC_fn_lEnsureDefaultSaveSlot(); lSlotId = 1; }
                if ((bReturn = fn_bLevelSaveGameAll()) == FALSE)
                    break;
                if ((bReturn = fn_bPlayerSaveGameAll()) == FALSE)
                    break;
                bReturn = fn_bSaveGameInSlot(lSlotId);
                g_stGameOptions.ulCurrentSlot = 1;
                break;

            case eFunc_LoadGame:
                if (lSlotId != 0)
                {
                    bReturn = fn_bLoadGameFromSlot(lSlotId);
                    g_stGameOptions.ulCurrentSlot = lSlotId;
                    if (fn_bLoadPlayerSaveGameAfterLoadLevel() && bReturn)
                        SAI_fn_bInitAllWhen(SAI_eInitWhenPlayerGameSavedLoaded);
                }
                break;

            case eFunc_EraseGame:
                if (lSlotId == 0) { GAM_PC_fn_lEnsureDefaultSaveSlot(); lSlotId = 1; }
                GAM_PC_fn_ucErasePrepSaveSlot(lSlotId);
                bReturn = GAM_PC_fn_ulRemoveSaveSlotNode(lSlotId);
                if (lSlotId == (long) g_stGameOptions.ulCurrentSlot)
                    g_stGameOptions.ulCurrentSlot = 0;
                break;

            case AI_PC_C_bSaveCurrentGameOptions:
                bReturn = GAM_PC_fn_ulEraseSaveSlotDir(lSlotId);
                if (GAM_PC_g_ulSaveSlotCount2 != 0)
                    g_stGameOptions.ulCurrentSlot = lSlotId;
                else
                    g_stGameOptions.ulCurrentSlot = 1;
                fn_bSaveCurrentGameOptions();
                g_bReInitAllDynamicActors = 1;
                break;

            default:
                break;
            }
        }
        break;

    case eFunc_GetCurrentSlot:
        bReturn = g_stGameOptions.ulCurrentSlot;
        break;

    default:
        break;
    }

    M_Full_GetSetParam_Integer( p_stValue, (long)bReturn );
    return (p_stTree);
}

void __cdecl fn_vReInitAllDynamicActors(void)
{
    fn_vReinitActors(gp_stDynamicWorld);
    fn_vReinitActors(gp_stInactiveDynamicWorld);
}

void __cdecl fn_vReinitActors(HIE_tdxHandleToSuperObject hSuperObj)
{
    struct tdstEngineObject_ *p_stEngineObject;
    HIE_tdxHandleToSuperObject hChild, hNextChild;
    long i;

    if( (HIE_fn_ulGetSuperObjectType(hSuperObj) == HIE_C_ulActor) )
    {
        p_stEngineObject = (tdstEngineObject *)M_GetEngineObject(hSuperObj);
        if(p_stEngineObject->h_Brain)
            fn_vReinitAIWithFlags(M_pstGetMindOfBrain(p_stEngineObject->h_Brain),OTI_WhenGameStart);
    }
    else
        HIE_M_ForEachMovingChildOf( hSuperObj, hChild, hNextChild, i )
            fn_vReinitActors(hChild);
}
