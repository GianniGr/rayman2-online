#include "SND/SND.h"
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "COL/COL.h"
#include "COL/CollGO.h"
#include "GAM.h"
#include "GAM/ToolCam.h"
#include "GAM/ZdxStuff.h"
#include "GEO/GeoObj.h"
#include "ERM/CpaError.h"
#include "HIE/HieSpObj.h"
#include "GAM/PlayAnim.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Collisio.h"
#include "PRF.h"

#define C_wStaticObject       0
#define C_wMobileObject       1

#define C_ulCustomBit_Projectile  0x00000008

/* 0x004A6974 */
long COL_g_lMaxNumberOfCollisions = COL_C_xMaxNumberOfCollisions;

/* 0x00494420 */
void fn_vNewTestStaticCollideFor2Characters(HIE_tdxHandleToSuperObject hCharacter,
                                                   ACP_tdxHandleOfObject _hDynamicZdm,
                                                   HIE_tdxHandleToSuperObject hStaticCharacter,
                                                   POS_tdstCompletePosition *p_stStartMatrix,
                                                   POS_tdstCompletePosition *p_stEndMatrix);

#include "PO/POProto.h"

#define PCS_MAIN
#include "PCS/PCS_Str.h"
#include "PCS/PCS_Hdl.h"
#include "PCS/PCS_Mcr.h"
#include "PCS/PCS_Prt.h"
#include "PCS/PCS_Fct.h"

#include "IPO/IPOFunct.h"

#include "PO/POStruc.h"

#include "SCT/SectExt.h"

#include "GAM/Always.h"

/* 0x0042DE30 */
PCS_tdxHandleToPhysicalCollSet PO_fn_hGetCollideSet(PO_tdxHandleToPhysicalObject _hPhysicalObject)
{
    return(_hPhysicalObject->_hCollideSet);
}

/* 0x00494270 */
ACP_tdxBool fn_bIsGeometricObjectValidForCollision(ACP_tdxHandleOfObject _hGeoObj)
{
    return (ACP_tdxBool)(GEO_xGetGeometricObjectNumberOfPoints(_hGeoObj) >= 1);
}
#define COL_M_hGetMechanicsMaterial(_hGameMat) \
    GMT_fn_hGetMechanicsMaterial((GMT_tdxHandleToGameMaterial)(_hGameMat))
extern COL_tdstCollisionCase *COL_g_stCollisionCaseReal;

long __cdecl COL_lHaveITakeSThgIntoTheMug(DNM_tdstMecObstacle *_a_stResultObstacle,
                                          HIE_tdxHandleToSuperObject _p_stSupObj,
                                          POS_tdstCompletePosition *_p_stStartPosition,
                                          POS_tdstCompletePosition *_p_stEndPosition)
{
   static MTH_tdxReal xSlideCoef   = MTH_C_ZERO;
   static MTH_tdxReal xReboundCoef = MTH_C_ZERO;

   ACP_tdxIndex               i;
   MTH3D_tdstVector           stDummy;
   long                       lResult = 0;
   long						  lParameter2 = 0;

   DNM_tdxHandleToMecMatCharacteristics hCollidedMechanicMaterial;
   DNM_tdstMecMatCharacteristics *p_stMechanicMaterial;

   MTH3D_M_vSetVectorElements(&stDummy,MTH_C_ZERO,MTH_C_ZERO,MTH_M_xConstFloatToReal(0.1f));

   if(g_ucIsEdInGhostMode && CAM_fn_bSuperObjectIsACamera(_p_stSupObj))
   {

	  DNM_M_eObstacleSetType(& _a_stResultObstacle [0] ,0);
	  return 0;
   }

   if (M_GetMSHandle (_p_stSupObj , CollSet) && CS_fn_hGetZdxList (C_ucTypeZdm , _p_stSupObj))
   {

			DNM_tdstMecObstacle *p_stCurrentResultObstacle;

		COL_g_stCollisionCaseReal = (COL_tdstCollisionCase *)_a_stResultObstacle;

	    COL_fn_vInitCollisionTable();

	  COL_fn_vNewStaticCollisionForCharacter (_p_stSupObj, fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_p_stSupObj,SectInfo)), _p_stStartPosition, _p_stEndPosition);

	  for
			(
				i = 0,   p_stCurrentResultObstacle = _a_stResultObstacle;
				i < COL_g_lNbElementsInTable;
				i ++,   p_stCurrentResultObstacle ++
			)

		  {

			lParameter2 = ((COL_tdstCollisionCase *)p_stCurrentResultObstacle)->sParameter2;

			 if( (lParameter2 & 0x1) == C_wMobileObject )
			 {
				HIE_tdxHandleToSuperObject hSOInCollision;

				hSOInCollision = (HIE_tdxHandleToSuperObject)((COL_tdstCollisionCase *)p_stCurrentResultObstacle)->p_vParameter1;
				DNM_M_eObstacleSetType(p_stCurrentResultObstacle, DNM_ObsType_Mobile);

			 }
			 else DNM_M_eObstacleSetType(p_stCurrentResultObstacle, DNM_ObsType_Scenery);

			 if ( lParameter2 & 0x2 )
				DNM_M_eObstacleSetType ( p_stCurrentResultObstacle, DNM_M_eObstacleGetType(p_stCurrentResultObstacle) | DNM_ObsType_DoubleEdge );

			 if(((COL_tdstCollisionCase *)p_stCurrentResultObstacle)->hStaticMaterial != NULL)
			 {
				hCollidedMechanicMaterial = GMT_fn_hGetMechanicsMaterial( ((COL_tdstCollisionCase *)p_stCurrentResultObstacle)->hStaticMaterial );

				if(DNM_fn_bIsMatCharacteristicsValid(hCollidedMechanicMaterial))
				{
				   p_stMechanicMaterial = DNM_fn_p_stMecMatCharacteristicsGiveBackSemantic(hCollidedMechanicMaterial);

				   DNM_M_xObstacleSetSlide(p_stCurrentResultObstacle, DNM_M_xMatCharacteristicsGetSlide(p_stMechanicMaterial));
				   DNM_M_xObstacleSetRebound(p_stCurrentResultObstacle, DNM_M_xMatCharacteristicsGetRebound(p_stMechanicMaterial));
				}
				else
				{
				   DNM_M_xObstacleSetSlide(p_stCurrentResultObstacle, xSlideCoef);
				   DNM_M_xObstacleSetRebound(p_stCurrentResultObstacle, xReboundCoef);

				}
			 }
			 else
			 {
				DNM_M_xObstacleSetSlide(p_stCurrentResultObstacle, xSlideCoef);
				DNM_M_xObstacleSetRebound(p_stCurrentResultObstacle, xReboundCoef);

			 }

			 lResult = i + 1;
		  }

   }

   return lResult;
}

/* 0x004943C0 */
void fn_vCollideStaticCharacterWithStaticPhysicals(
    HIE_tdxHandleToSuperObject _hDynamicCharacter,
    ACP_tdxHandleOfObject     _hDynamicGeoCol,
    HIE_tdxHandleToSuperObject _hModule,
    POS_tdstCompletePosition *p_stStartMatrix,
    POS_tdstCompletePosition *p_stEndMatrix)
{
	PCS_tdxHandleToPhysicalCollSet hStaticCollSet = PO_fn_hGetCollideSet ( ( PO_tdxHandleToPhysicalObject ) HIE_fn_hGetSuperObjectObject ( _hModule ) ) ;

    if (hStaticCollSet)
    {
		GEO_tdstGeometricObject * p_stStaticGeoColl = PCS_fn_hGetGeoObjOfPhysicalCollSet ( C_ucTypeZdr , hStaticCollSet ) ;

        if (p_stStaticGeoColl)
        {
            COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(
                _hDynamicGeoCol, p_stStartMatrix, p_stEndMatrix, p_stStaticGeoColl,
                HIE_fn_hGetSuperObjectGlobalMatrix(_hModule),
                (void *)_hModule, C_wMobileObject,
                (ACP_tdxBool)HIE_fn_SO_bHasNoTransformationMatrix(_hModule),
                (ACP_tdxBool)HIE_fn_SO_bHasZoomInsteadOfScale(_hDynamicCharacter));
        }
    }
}

/* 0x00494420 */
void fn_vNewTestStaticCollideFor2Characters(HIE_tdxHandleToSuperObject hCharacter,
                                                   ACP_tdxHandleOfObject _hDynamicZdm,
                                                   HIE_tdxHandleToSuperObject hStaticCharacter,
                                                   POS_tdstCompletePosition *p_stStartMatrix,
                                                   POS_tdstCompletePosition *p_stEndMatrix)
{
    GEO_tdxHandleToBoundingSphere hBoundingVolumeCharacter = NULL;
    GEO_tdxHandleToBoundingSphere hBoundingVolumeStaticCharacter = NULL;
    CHN_tdxHandleToChannel hChannel;
    MS_tdxHandleToCollSet hStaticCollSet;
    MS_tdxHandleToCollSet hDynamicCollSet;
    HIE_tdxHandleToSuperObject			hMainChar ;

    if (! M_ObjectIsActive ((struct tdstEngineObject_ *) HIE_fn_hGetSuperObjectObject (hStaticCharacter)))
    {
        return;
    }

    if ( HIE_fn_SO_bIsNotPickable ( hStaticCharacter ) )
    {
        return;
    }

    hDynamicCollSet = M_GetMSHandle (hCharacter, CollSet);
    hStaticCollSet  = M_GetMSHandle (hStaticCharacter, CollSet);

    if ( CS_fn_ucGetCharacterPriority ( hDynamicCollSet ) < ( hStaticCollSet ? CS_fn_ucGetCharacterPriority( hStaticCollSet ) : 0 ) )
    {
        return;
    }

    /* 0x00500578 */
    hMainChar = g_stEngineStructure.g_hMainActor;

    if ( hDynamicCollSet )
    {

        if
        (
            fn_bCollSetGetCharacterNoCollisionWithProjectile (hDynamicCollSet) &&
            (fn_ulStandardGameGetCustomBitsSO (hStaticCharacter) & C_ulCustomBit_Projectile)
        )
        {
            return;
        }

        if ( hStaticCharacter == hMainChar )
        {

            if ( fn_bCollSetGetCharacterNoCollisionWithMainCharacter ( hDynamicCollSet ) )
                return ;
        }
        else
        {

            if
            (
                fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter ( hDynamicCollSet )
                && ! fn_ucIsAnAlwaysObject ( ( tdstEngineObject *)  HIE_fn_hGetSuperObjectObject ( hStaticCharacter ) )
            )
                return ;
        }
    }

    if ( hStaticCollSet )
    {

        if
        (
            fn_bCollSetGetCharacterNoCollisionWithProjectile (hStaticCollSet) &&
            (fn_ulStandardGameGetCustomBitsSO (hCharacter) & C_ulCustomBit_Projectile)
        )
        {
            return;
        }

        if ( hMainChar == hCharacter )
        {

            if ( fn_bCollSetGetCharacterNoCollisionWithMainCharacter ( hStaticCollSet ) )
                return ;
        }
        else
        {

            if
            (
                fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter ( hStaticCollSet )
                && ! fn_ucIsAnAlwaysObject ( ( tdstEngineObject * ) HIE_fn_hGetSuperObjectObject ( hCharacter ) )
            )
                return ;
        }
    }

    hBoundingVolumeCharacter = ( GEO_tdxHandleToBoundingSphere ) HIE_fn_hGetSuperObjectBoundingVolume( hCharacter ) ;
    hBoundingVolumeStaticCharacter = ( GEO_tdxHandleToBoundingSphere ) HIE_fn_hGetSuperObjectBoundingVolume ( hStaticCharacter ) ;

    if ( hBoundingVolumeCharacter && hBoundingVolumeStaticCharacter )
    if
    (
        ! COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj (
            hBoundingVolumeCharacter, p_stEndMatrix,
            (void *) hBoundingVolumeStaticCharacter ,
            HIE_fn_hGetSuperObjectGlobalMatrix ( hStaticCharacter ) ,
            ( ACP_tdxBool ) HIE_fn_SO_bHasNoTransformationMatrix ( hStaticCharacter ) ,
            ( ACP_tdxBool ) HIE_fn_SO_bHasZoomInsteadOfScale ( hCharacter ) ,
            FALSE
        )
    )
    {
        return;
    }

    PRF_fn_vIncreaseVariable( PRF_C_ulVarDynColl, hCharacter, 1 );

    if ( hStaticCollSet )
    {
        GEO_tdstGeometricObject * hStaticZdr = fn_hStaticMakeOneObjectFromManyZdx ( C_ucTypeZdr , hStaticCharacter ) ;

        if ( fn_bIsGeometricObjectValidForCollision (hStaticZdr) )
        {
            COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(
                _hDynamicZdm, p_stStartMatrix, p_stEndMatrix,
                hStaticZdr, HIE_fn_hGetSuperObjectGlobalMatrix (hStaticCharacter),
                (void *) hStaticCharacter, C_wMobileObject,
                (ACP_tdxBool) HIE_fn_SO_bHasNoTransformationMatrix(hStaticCharacter),
                (ACP_tdxBool) HIE_fn_SO_bHasZoomInsteadOfScale(hCharacter)
            );
        }
    }

    hChannel = fn_h3dDataGetFirstActiveChannel (M_GetMSHandle (hStaticCharacter , 3dData));
    while ( hChannel )
    {
        HIE_tdxHandleToSuperObject hModule = hChannel->hZoomSupObject ? hChannel->hZoomSupObject : hChannel->hSupObject ;

        if
        (
            ( HIE_fn_ulGetSuperObjectType (hModule) == HIE_C_ulPO )
            && ( ! ( HIE_M_xGetSuperObjectMember(hModule, ulFlags) & HIE_C_Flag_ulHidden ) )
        )
        {
            fn_vCollideStaticCharacterWithStaticPhysicals (
                hCharacter ,
                _hDynamicZdm ,
                hModule ,
                p_stStartMatrix , p_stEndMatrix
            ) ;
        }
        hChannel = hChannel -> p_stNextActiveChannel ;
    }
}

void __cdecl COL_fn_vNewStaticCollisionForCharacter(HIE_tdxHandleToSuperObject _hCharacter,
                                                   HIE_tdxHandleToSuperObject _hSector,
                                                   POS_tdstCompletePosition *_p_stStartMatrix,
                                                   POS_tdstCompletePosition *_p_stEndMatrix)
{
    MS_tdxHandleToCollSet hCollSet;
    SECT_tdxHandleOfElementLstCharacter hCharacterList;
    SECT_tdxHandleOfElementLstCollisionInteraction hCollisionList;
    ACP_tdxHandleOfObject hDynamicZDM;
    HIE_tdxHandleToSuperObject hStaticCharacter ;
    GEO_tdxHandleToParallelBox hParallelBoxStatic = NULL;
    GEO_tdxHandleToBoundingSphere hBoundingSphereStatic = NULL;
    MTH3D_tdstVector stMove;
    GEO_tdstParallelBox stBackupParallelBox = { 0 };
    MTH_tdxReal xBackupSphereRadius = 0.0f;

    long i, j;

    hDynamicZDM = fn_hMakeOneObjectFromManyZdx(C_ucTypeZdm, _hCharacter);

    PRF_fn_vStartChrono( PRF_C_ulFctCollisionsChar, _hCharacter );

    hCollSet = M_GetMSHandle(_hCharacter, CollSet);

    MTH3D_M_vSubVector(&stMove, POS_fn_p_stGetTranslationVector(_p_stEndMatrix), POS_fn_p_stGetTranslationVector(_p_stStartMatrix));

    if (HIE_fn_SO_bHasABoxBoundingVolume(_hCharacter))
    {
        hParallelBoxStatic = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(_hCharacter);
        memcpy(&stBackupParallelBox, hParallelBoxStatic, sizeof(GEO_tdstParallelBox));
        if (MTH_M_bGreaterZero(MTH3D_M_xGetXofVector(&stMove)))
            MTH3D_M_vSetXofVector(&(hParallelBoxStatic->stMaxPoint), MTH_M_xAdd(MTH3D_M_xGetXofVector(&(hParallelBoxStatic->stMaxPoint)), MTH3D_M_xGetXofVector(&stMove)))
        else
            MTH3D_M_vSetXofVector(&(hParallelBoxStatic->stMinPoint), MTH_M_xAdd(MTH3D_M_xGetXofVector(&(hParallelBoxStatic->stMinPoint)), MTH3D_M_xGetXofVector(&stMove)))

        if (MTH_M_bGreaterZero(MTH3D_M_xGetYofVector(&stMove)))
            MTH3D_M_vSetYofVector(&(hParallelBoxStatic->stMaxPoint), MTH_M_xAdd(MTH3D_M_xGetYofVector(&(hParallelBoxStatic->stMaxPoint)), MTH3D_M_xGetYofVector(&stMove)))
        else
            MTH3D_M_vSetYofVector(&(hParallelBoxStatic->stMinPoint), MTH_M_xAdd(MTH3D_M_xGetYofVector(&(hParallelBoxStatic->stMinPoint)), MTH3D_M_xGetYofVector(&stMove)))

        if (MTH_M_bGreaterZero(MTH3D_M_xGetZofVector(&stMove)))
            MTH3D_M_vSetZofVector(&(hParallelBoxStatic->stMaxPoint), MTH_M_xAdd(MTH3D_M_xGetZofVector(&(hParallelBoxStatic->stMaxPoint)), MTH3D_M_xGetZofVector(&stMove)))
        else
            MTH3D_M_vSetZofVector(&(hParallelBoxStatic->stMinPoint), MTH_M_xAdd(MTH3D_M_xGetZofVector(&(hParallelBoxStatic->stMinPoint)), MTH3D_M_xGetZofVector(&stMove)))
    }
    else
    {
        hBoundingSphereStatic = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hCharacter);
        xBackupSphereRadius = hBoundingSphereStatic->xRadius;
        hBoundingSphereStatic->xRadius = MTH_M_xAdd(hBoundingSphereStatic->xRadius, MTH3D_M_xNormVector(&stMove));
    }

    if (! fn_bCollSetGetCharacterNoCollisionWithProjectile         (hCollSet) ||
        ! fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter (hCollSet) ||
        ! fn_bCollSetGetCharacterNoCollisionWithMainCharacter      (hCollSet))
    {

        SECT_M_ForEachCharListInSector ( _hSector, hCharacterList, i )
        {
            hStaticCharacter = SECT_GetCharacterInList ( hCharacterList ) ;
            if ( _hCharacter != hStaticCharacter )
            {
                fn_vNewTestStaticCollideFor2Characters (
                    _hCharacter , hDynamicZDM , hStaticCharacter ,
                    _p_stStartMatrix , _p_stEndMatrix
                ) ;
            }
        }

        if (! fn_bCollSetGetCharacterNoCollisionWithOtherSectors (hCollSet))
        {
            SECT_M_ForEachCollisionNodeInCollisionInteractionList ( _hSector , hCollisionList , i )
            {
                SECT_M_ForEachCharListInSector ( SECT_GetSectorInCollisionList ( hCollisionList ) , hCharacterList, j )
                {
                    hStaticCharacter = SECT_GetCharacterInList ( hCharacterList ) ;

                    if ( _hCharacter != hStaticCharacter )
                    {
                        fn_vNewTestStaticCollideFor2Characters (
                            _hCharacter , hDynamicZDM , hStaticCharacter ,
                            _p_stStartMatrix , _p_stEndMatrix
                        ) ;
                    }
                }
            }
        }
    }

    PRF_fn_vStopChrono( PRF_C_ulFctCollisionsChar, _hCharacter );

    if (! fn_bCollSetGetCharacterNoCollisionWithMap (hCollSet) && ! SECT_fn_bIsThisSectorVirtual (_hSector))
    {

        COL_fn_vStaticCollisionWithPartOfTreeForSector (_hCharacter, _hSector, hDynamicZDM, _p_stStartMatrix, _p_stEndMatrix);

        if (! fn_bCollSetGetCharacterNoCollisionWithOtherSectors (hCollSet))
        {
            SECT_M_ForEachCollisionNodeInCollisionInteractionList ( _hSector, hCollisionList, i )
            {
                HIE_tdxHandleToSuperObject hSectorToCollide = SECT_GetSectorInCollisionList (hCollisionList);
                if (! SECT_fn_bIsThisSectorVirtual (hSectorToCollide))
                {
                    COL_fn_vStaticCollisionWithPartOfTreeForSector (_hCharacter, hSectorToCollide, hDynamicZDM,
                        _p_stStartMatrix, _p_stEndMatrix);
                }
            }
        }
    }

    if (HIE_fn_SO_bHasABoxBoundingVolume(_hCharacter))
    {
        hParallelBoxStatic = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(_hCharacter);
        memcpy(hParallelBoxStatic, &stBackupParallelBox, sizeof(GEO_tdstParallelBox));
    }
    else
    {
        hBoundingSphereStatic = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hCharacter);
        hBoundingSphereStatic->xRadius = xBackupSphereRadius;
    }

    return;

}

/* 0x004948A0 */
void __cdecl COL_fn_vStaticCollisionWithPartOfTreeForSector(HIE_tdxHandleToSuperObject _p_stEngineObj,
                                                            HIE_tdxHandleToSuperObject _p_stSuperObj,
                                                            GEO_tdstGeometricObject * _p_stDynamicGeoColl,
                                                            POS_tdstCompletePosition *_p_stStartMatrix,
                                                            POS_tdstCompletePosition *_p_stEndMatrix)
{
  unsigned long p;
  HIE_tdxHandleToSuperObject		pChild;
  GEO_tdstGeometricObject *			p_stStaticGeoColl;
  PO_tdxHandleToPhysicalObject		hPhysicalObject;
  PCS_tdxHandleToPhysicalCollSet	hPhyCollSet;
  GEO_tdxHandleToBoundingSphere		hBoundingVolumeCharacter = NULL;
  GEO_tdxHandleToParallelBox		hParallelBoxStatic = NULL;
  GEO_tdxHandleToBoundingSphere		hBoundingSphereStatic = NULL;
  void					*			hBoundingVolumeStatic;
  long								lType;

  if (HIE_fn_SO_bIsNotPickable( _p_stSuperObj ) )
  {
	  return;
  }

  hBoundingVolumeCharacter = HIE_fn_hGetSuperObjectBoundingVolume (_p_stEngineObj);
  if(HIE_fn_SO_bHasABoxBoundingVolume (_p_stSuperObj))
  {
	  hParallelBoxStatic = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(_p_stSuperObj);
	  hBoundingVolumeStatic = (void *)hParallelBoxStatic;
  }
  else
  {
	  hBoundingSphereStatic = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_p_stSuperObj);
	  hBoundingVolumeStatic = (void *)hBoundingSphereStatic;
  }

  if (hBoundingVolumeCharacter && hBoundingVolumeStatic)
  {
			 if (! COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj (hBoundingVolumeCharacter , _p_stEndMatrix ,
				 hBoundingVolumeStatic, HIE_fn_hGetSuperObjectGlobalMatrix (_p_stSuperObj),
				 (ACP_tdxBool) HIE_fn_SO_bHasNoTransformationMatrix (_p_stSuperObj),
				 (ACP_tdxBool) HIE_fn_SO_bHasZoomInsteadOfScale     (_p_stEngineObj),
				 (ACP_tdxBool) HIE_fn_SO_bHasABoxBoundingVolume     (_p_stSuperObj)))
	  {
		  if(HIE_fn_SO_bCheckChildren(_p_stSuperObj))
		  {
			  HIE_M_ForEachChildOf ( _p_stSuperObj, pChild, p )
			  {
				  COL_fn_vStaticCollisionWithPartOfTreeForSector (_p_stEngineObj, pChild, _p_stDynamicGeoColl, _p_stStartMatrix, _p_stEndMatrix);
			  }
			  return;
		  }
		  else
			  return;
	  }
   }

	PRF_fn_vSetIndependantVariable( PRF_C_ulIdpCollComputed, 0 );

	lType = HIE_fn_ulGetSuperObjectType(_p_stSuperObj);

	if (lType & ( HIE_C_ulIPO | HIE_C_ulIPO_Mirror))
	{
		hPhysicalObject = IPO_fn_hGetPhysicalObject((IPO_tdxHandleToInstanciatedPhysicalObject)HIE_fn_hGetSuperObjectObject(_p_stSuperObj));
		hPhyCollSet = PO_fn_hGetCollideSet(hPhysicalObject);
		if ( hPhyCollSet )
		{
			p_stStaticGeoColl = PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hPhyCollSet);
			COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2 (_p_stDynamicGeoColl, _p_stStartMatrix, _p_stEndMatrix, p_stStaticGeoColl, HIE_fn_hGetSuperObjectGlobalMatrix(_p_stSuperObj),
				(void *) _p_stSuperObj , C_wStaticObject ,
				(ACP_tdxBool) HIE_fn_SO_bHasNoTransformationMatrix(_p_stSuperObj),
				(ACP_tdxBool) HIE_fn_SO_bHasZoomInsteadOfScale(_p_stEngineObj));
		}
	}

  HIE_M_ForEachChildOf ( _p_stSuperObj, pChild, p )
  {
	COL_fn_vStaticCollisionWithPartOfTreeForSector (_p_stEngineObj, pChild, _p_stDynamicGeoColl, _p_stStartMatrix, _p_stEndMatrix);
  }
}
#define COL_PC_HIE_C_ulPO                0x00000008u
#define COL_PC_HIE_C_Flag_ulHidden       0x00000002u
