#include "SCT/Sector.h"
#include "SCT/Specif/PC_Sector.h"
#include "GAM/GameEng.h"
#include "GLI/watrplan.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "GAM.h"
#include "HIE/HieSpObj.h"
#include "GEO/GeoMem.h"

#include "GLI/GLI_Defn.h"

#include "SCT/SectExt.h"

float SCT_PC_g_xMirrorHeightOffset;	/* 0x005040D4 */

/* 0x0044BC10 */
void SECT_fn_vGetMinPointInBorder (SECT_tdxHandleOfSectorObject  _hSector,
								   MTH3D_tdstVector				*_p_stMinPoint)
{
    MTH3D_M_vCopyVector(_p_stMinPoint, &_hSector->stMinMaxPoints[0]);
}

/* 0x0044BC30 */
void SECT_fn_vGetMaxPointInBorder (SECT_tdxHandleOfSectorObject	 _hSector,
								   MTH3D_tdstVector				*_p_stMaxPoint)
{
    MTH3D_M_vCopyVector(_p_stMaxPoint, &_hSector->stMinMaxPoints[1]);
}

/* 0x0044BC50 */
void SECT_fn_vGetCenterOfBorder (SECT_tdxHandleOfSectorObject _hSector,
								 MTH3D_tdstVector			 *_p_stCenter)
{
    MTH3D_M_vAddVector(_p_stCenter, &_hSector->stMinMaxPoints[0], &_hSector->stMinMaxPoints[1]);
    MTH3D_M_vDivScalarVector(_p_stCenter, _p_stCenter, MTH_C_2);
}

SECT_tdxHandleOfElementLstCharacter __cdecl SECT_fn_hCreateElementLstCharacter(void)
{
  SECT_tdxHandleOfElementLstCharacter hCharacterElement = NULL;

  GEO_M_CPAMalloc( hCharacterElement, SECT_tdxHandleOfElementLstCharacter, sizeof(SECT_tdstListOfSOCharacters), E_uwGEONotEnoughtMemory);

  LST2_M_DynamicInitElement(hCharacterElement);
  return hCharacterElement;
}

/* 0x0044BCC0 */
SECT_tdxHandleOfElementLstDNMLights SECT_fn_hCreateElementLstDNMLights(void)
{
    SECT_tdxHandleOfElementLstDNMLights hDNMLightsElement = NULL;

    GEO_M_CPAMalloc(hDNMLightsElement, SECT_tdxHandleOfElementLstDNMLights,
                    sizeof(struct SECT_tdstListOfDNMLights_), E_uwGEONotEnoughtMemory);

    LST2_M_DynamicInitElement(hDNMLightsElement);
    return hDNMLightsElement;
}

/* 0x0044BDC0 */
BOOL SECT_fn_bIsInBorderBox (MTH3D_tdstVector *_p_stPosition, SECT_tdxHandleOfSectorObject _hSector)
{
    MTH3D_tdstVector stMin, stMax;

    SECT_fn_vGetMinPointInBorder(_hSector, &stMin);
    SECT_fn_vGetMaxPointInBorder(_hSector, &stMax);

    if ((_p_stPosition->xX < stMin.xX) || (_p_stPosition->xX > stMax.xX))
        return FALSE;

    if ((_p_stPosition->xY < stMin.xY) || (_p_stPosition->xY > stMax.xY))
        return FALSE;

    if ((_p_stPosition->xZ < stMin.xZ) || (_p_stPosition->xZ > stMax.xZ))
        return FALSE;

    return TRUE;
}

/* 0x0044BE50 */
HIE_tdxHandleToSuperObject __cdecl SECT_fn_hResearchInWhatSectorIAm(HIE_tdxHandleToSuperObject SECT_hFatherSector,
                                                              MTH3D_tdstVector *p_stAbsolutePosition)
{
	SECT_tdxHandleOfSectorObject	hSectorObject;
	HIE_tdxHandleToSuperObject		hSectorWhereIAm;
	HIE_tdxHandleToSuperObject		hVirtualSectorWhereIAm;
	HIE_tdxHandleToSuperObject		hCurrentSector;
	HIE_tdxHandleToSuperObject		hLastSector=NULL;
	MTH3D_tdstVector				stDistance;
	ACP_tdxIndex					xInd;
	MTH_tdxReal						xNearDistance;
	MTH_tdxReal						xCurrentDistance;
	MTH_tdxReal						xVirtualDistance;
	char							cCurrentPriority;
	char							cVirtualPriority;

	cCurrentPriority		= C_SectorMinPriority;
	cVirtualPriority		= C_SectorMinPriority;
	xCurrentDistance		= MTH_C_InfinitPlus;
	xVirtualDistance		= MTH_C_InfinitPlus;
	xNearDistance			= MTH_C_InfinitPlus;
	hSectorWhereIAm			= NULL;
	hVirtualSectorWhereIAm	= NULL;

	HIE_M_ForEachChildOf(SECT_hFatherSector,hCurrentSector,xInd)
	{

		hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hCurrentSector);

		hLastSector = hCurrentSector;

		if (SECT_fn_bIsInBorderBox(p_stAbsolutePosition, hSectorObject))
		{
			SECT_fn_vGetCenterOfBorder(hSectorObject, &stDistance);
			MTH3D_M_vSubVector(&stDistance, &stDistance, p_stAbsolutePosition);
			xNearDistance = MTH3D_M_xNormVector(&stDistance);
			if (!hSectorObject->xVirtual)
			{
				if (hSectorObject->cPriority > cCurrentPriority)
				{
					hSectorWhereIAm = hCurrentSector;
					xCurrentDistance = xNearDistance;
					cCurrentPriority = hSectorObject->cPriority;
				}
				else if ((hSectorObject->cPriority == cCurrentPriority) && (xNearDistance < xCurrentDistance))
				{
					hSectorWhereIAm = hCurrentSector;
					xCurrentDistance = xNearDistance;
				}
			}
			else
			{
				if (hSectorObject->cPriority > cVirtualPriority)
				{
					hVirtualSectorWhereIAm = hCurrentSector;
					xVirtualDistance = xNearDistance;
					cVirtualPriority = hSectorObject->cPriority;
				}
				else if ((hSectorObject->cPriority == cVirtualPriority) && (xNearDistance < xVirtualDistance))
				{
					hVirtualSectorWhereIAm = hCurrentSector;
					xVirtualDistance = xNearDistance;
				}
			}
		}
	}

	if (hSectorWhereIAm == NULL)
		hSectorWhereIAm = hVirtualSectorWhereIAm;

	if (hSectorWhereIAm == NULL)
		hSectorWhereIAm = hLastSector;

	return hSectorWhereIAm;
}

void SCT_fn_vTestChangeSectorWithHistory (MTH3D_tdstVector			 *_p_stBeforeAbsolutePosition,
                                          MTH3D_tdstVector			 *_p_stAfterAbsolutePosition,
                                          HIE_tdxHandleToSuperObject *_p_hSectorSOWhereIWas)
{
	SECT_tdxHandleOfElementLstCollisionInteraction	hCollisionNode;
	SECT_tdxHandleOfSectorObject					hSectorObject;
	SECT_tdxHandleOfSectorObject					hCurrentSectorObject;
	HIE_tdxHandleToSuperObject						hCurrentSector, hCollideSector;
	long											iInd;

	hCurrentSector = *_p_hSectorSOWhereIWas;
	hCurrentSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hCurrentSector);

	if (SECT_fn_bIsInBorderBox(_p_stAfterAbsolutePosition, hCurrentSectorObject) && !hCurrentSectorObject->xVirtual)
	{

		SECT_M_ForEachCollisionNodeInCollisionInteractionList(hCurrentSector, hCollisionNode, iInd)
		{

			hCollideSector = SECT_GetSectorInCollisionList(hCollisionNode);
			hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hCollideSector);

			if (hSectorObject->cPriority <= hCurrentSectorObject->cPriority)
				return;

			else if( !hSectorObject->xVirtual && SECT_fn_bIsInBorderBox(_p_stAfterAbsolutePosition,hSectorObject) )

			{
				*_p_hSectorSOWhereIWas = hCollideSector;
				return;
			}
		}

		return;
	}

	SECT_M_ForEachCollisionNodeInCollisionInteractionList(hCurrentSector, hCollisionNode, iInd)
	{

		hCollideSector = SECT_GetSectorInCollisionList(hCollisionNode);
		hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hCollideSector);

		if( !hSectorObject->xVirtual && SECT_fn_bIsInBorderBox(_p_stAfterAbsolutePosition,hSectorObject) )

		{
			*_p_hSectorSOWhereIWas = hCollideSector;
			return;
		}
	}

	*_p_hSectorSOWhereIWas = SECT_fn_hResearchInWhatSectorIAm(HIE_fn_hGetSuperObjectFather(hCurrentSector), _p_stAfterAbsolutePosition);

}

void SECT_fn_vIsolateCharListNode(
                                  SECT_tdxHandleOfElementLstCharacter hNode)
{
  LST2_M_DynamicIsolate( hNode);
}

/* 0x0044c0d0 */
void __cdecl SECT_fn_vAddTailCharListNode(HIE_tdxHandleToSuperObject hSector,
                                          SECT_tdxHandleOfElementLstCharacter hNode)
{
  LST2_M_DynamicAddTail( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfCharacters,hNode);
}

/* 0x0044c170 */
void __cdecl SECT_fn_vAddHeadCharListNode(HIE_tdxHandleToSuperObject hSector,
                                          SECT_tdxHandleOfElementLstCharacter hNode)
{
  LST2_M_DynamicAddHead( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfCharacters,hNode);
}

void SECT_fn_vIsolateDNMLightsListNode(
                                       SECT_tdxHandleOfElementLstDNMLights hNode)
{
  LST2_M_DynamicIsolate( hNode);
}

/* 0x0044c210 */
void __cdecl SECT_fn_vAddTailDNMLightsListNode(HIE_tdxHandleToSuperObject hSector,
                                               SECT_tdxHandleOfElementLstDNMLights hNode)
{
  LST2_M_DynamicAddTail( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfDNMLights, hNode);
}

/* 0x0044C2C0 */
ACP_tdxBool SECT_fn_bIsThisSectorVirtual(HIE_tdxHandleToSuperObject _hSprObjSector)
{
    return ((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector))->xVirtual;
}

/* 0x0044C2D0 */
char fn_cGetSectorCameraType(HIE_tdxHandleToSuperObject _hSprObjSector)
{
    return ((SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject (_hSprObjSector)) -> cCameraType;
}

/* 0x0044C2E0 */
MTH_tdxReal fn_xGetSectorZFar(HIE_tdxHandleToSuperObject _hSprObjSector)
{
    return ((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector))->xZFar;
}

/* 0x0044C2F0 */
MTH3D_tdstVector *SECT_fn_p_stGetMinPointInBorder(SECT_tdxHandleOfSectorObject _hSector)
{
    return &_hSector->stMinMaxPoints[0];
}

/* 0x0044C300 */
MTH3D_tdstVector *SECT_fn_p_stGetMaxPointInBorder(SECT_tdxHandleOfSectorObject _hSector)
{
    return &_hSector->stMinMaxPoints[1];
}
