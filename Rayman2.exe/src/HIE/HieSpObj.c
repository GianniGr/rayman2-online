#include "SPO.h"
#include "GMT/GmtVProt.h"
#include "SPO/HieExt.h"
#include "HIE/Specif/PC_HieSpObj.h"
#include "POS.h"

#include <stdlib.h>
#include <string.h>

#include "GEO/GeoMem.h"
#include "GLI/Specif/PC_Globals.h"

/* 0x00514EE0 */
POS_tdstCompletePosition HIE_g_a_stCameraMatrixStack[HIE_C_lMaxMatrixInStack + 1];

HIE_tdxHandleToSuperObject	gd_hFixSPO[HIE_C_MaxNumberOfSPOInTheFix] ;
HIE_tdxHandleToSuperObject	gd_hFixSPOSave[HIE_C_MaxNumberOfSPOInTheFix] ;
unsigned char gd_ucContextOfSPOSave[HIE_C_MaxNumberOfSPOInTheFix] ;
unsigned char g_ucContext = 0 ;   /* 0x004B98D8 */
/* 0x00514EA0 */
long HIE_gs_lCurrentFrame;

void *HIE_g_a_hMatrixStack_backing[1 + HIE_C_lMaxMatrixInStack];
#define HIE_g_a_hMatrixStack        (HIE_g_a_hMatrixStack_backing + 1)

/* 0x00413790 */
unsigned char __cdecl fn_ucStdGameCheckValidity(HIE_tdxHandleToSuperObject _h_SprObj);

#include "SPO/Specif/HieFunc.h"

#include "GLI.h"
#include "MMG/CpaMmg.h"
#include "MMG/ErrMmg.h"
#include "ERM/CpaError.h"

#include "LST/LstDef2.h"
#include "SPO/HieDef.h"

#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "SPO/HieMtStk.h"

#undef HIE_fn_bIsSuperObjectValid
ACP_tdxBool __cdecl HIE_fn_bIsSuperObjectValid(HIE_tdxHandleToSuperObject _hSprObj);

#undef HIE_fn_vSetSuperObjectObjectAndType
void HIE_fn_vSetSuperObjectObjectAndType(HIE_tdxHandleToSuperObject _hSprObj,
                                         HIE_tdxHandleToVoid _hObj,
                                         unsigned long _ulType)
{

    if (_hObj == NULL)
        _ulType = HIE_C_ulSuperObject;

    HIE_M_vSetSuperObjectMember(_hSprObj, ulTypeOfLinkedObject, _ulType);
    HIE_M_vSetSuperObjectMember(_hSprObj, hLinkedObject.p_Void, _hObj);
}

extern ACP_tdxIndex g_xFixIndexSave;

void SPO_ReinitSuperimposedArray(void)
{
  ACP_tdxIndex xIndex ;
  for ( xIndex = 0 ; xIndex < g_xFixIndex ; xIndex ++ ) {
    gd_hFixSPO[xIndex]->ulFlags &= ~(HIE_C_Flag_ulSuperimposed | HIE_C_Flag_ulNotPickable );
  }
  g_xFixIndex = 0 ;
  g_ucContext = 0 ;
  g_xFixIndexSave = 0 ;
}

HIE_tdxHandleToSuperObject HIE_fn_hGetElementFormFixViewport(ACP_tdxIndex xIndex)
{
  if ( xIndex < g_xFixIndex ) {
    return ( gd_hFixSPO[xIndex] ) ;
  }
  else
    return NULL ;
}

void HIE_fn_SO_vSetSuperimposedFlag(HIE_tdxHandleToSuperObject _hSO)
{
	if ( (_hSO->ulFlags & HIE_C_Flag_ulSuperimposed ) == HIE_C_Flag_ulSuperimposed )
		return ;

	_hSO->ulFlags |= (HIE_C_Flag_ulSuperimposed | HIE_C_Flag_ulNotPickable );

	if ( g_xFixIndex < HIE_C_MaxNumberOfSPOInTheFix ) {
		gd_hFixSPO[g_xFixIndex] = _hSO ;
		g_xFixIndex ++ ;
	}

}

void HIE_fn_SO_vClearSuperimposedFlag(HIE_tdxHandleToSuperObject _hSO)
{
	ACP_tdxIndex xIndex;

	if ( (_hSO->ulFlags & HIE_C_Flag_ulSuperimposed ) != HIE_C_Flag_ulSuperimposed )
		return ;

	_hSO->ulFlags &= ~(HIE_C_Flag_ulSuperimposed | HIE_C_Flag_ulNotPickable );

	if (g_xFixIndex == 0)
		return;

	for ( xIndex = 0; xIndex < HIE_C_MaxNumberOfSPOInTheFix; xIndex ++ )
	{
		if ( gd_hFixSPO[xIndex] == _hSO )
		{

			g_xFixIndex --;
			if (g_xFixIndex != 0)
				gd_hFixSPO[xIndex] = gd_hFixSPO[g_xFixIndex];
			gd_hFixSPO[g_xFixIndex] = NULL;
			break;
		}
	}
}

void HIE_fn_SO_SwitchSuperImposedTab(long lParam)
{
	int i ;

	if ( lParam )
	{

		if ( g_xFixIndex )
		{
			for ( i=0 ; i<g_xFixIndex ; i++ )
			{
				gd_hFixSPOSave[g_xFixIndexSave++] = gd_hFixSPO[i] ;
				gd_ucContextOfSPOSave[i] = g_ucContext ;
			}
			g_xFixIndex = 0 ;
		}
		g_ucContext ++ ;
	}
	else
	{

		unsigned char fn_ucStdGameCheckValidity(HIE_tdxHandleToSuperObject _h_SprObj) ;
		g_ucContext -- ;
		if ( g_xFixIndexSave )
		{
			g_xFixIndex = 0 ;
			for ( ; (g_xFixIndexSave>0) && (gd_ucContextOfSPOSave[g_xFixIndexSave-1] == g_ucContext) ; g_xFixIndexSave-- )
			{
				if ( fn_ucStdGameCheckValidity(gd_hFixSPOSave[g_xFixIndexSave-1]))
				{
					gd_hFixSPO[g_xFixIndex++] = gd_hFixSPOSave[g_xFixIndexSave-1] ;
				}
			}
		}
	}
}

void HIE_fn_vSetSuperObjectExcluLight(HIE_tdxHandleToSuperObject _hSprObj,
                                      unsigned char _bExcluLight)
{
	if( _bExcluLight )
		_hSprObj->ulFlags |= HIE_C_Flag_ExcluLight;
	else
		_hSprObj->ulFlags &= ~HIE_C_Flag_ExcluLight;
}

void HIE_fn_vIsolate(HIE_tdxHandleToSuperObject _hSprObj)
{

    HIE_M_vIsolate(_hSprObj);
}

void HIE_fn_vPseudoIsolate(HIE_tdxHandleToSuperObject _hSprObj)
{
	HIE_tdxHandleToSuperObject hNext;

	hNext = LST2_M_DynamicGetNextElement(_hSprObj);

	HIE_M_vIsolate(_hSprObj);

	LST2_M_DynamicSetNextElement(_hSprObj,hNext);
}

ACP_tdxBool __cdecl HIE_fn_bIsSuperObjectValid(HIE_tdxHandleToSuperObject hSuperObject)
{
	return (hSuperObject)!=HIE_C_InvalidSuperObject;
}

/* 0x0042dd10 */
/* extern, as SPO/HieMtStk.h declares it (C refuses static after an extern declaration) */
void GEO_fn_vDestroyMatrix(GEO_tdxHandleToMatrix hMatrix)
{
    /* 0x0042DD10 */
    GMT_fn_vDestroyFor3DOS((GMT_tdxHandleToGameMaterial)hMatrix);
}

/* 0x00443160 */
void HIE_fn_vDestroySuperObject(HIE_tdstSuperObject *hOldSuperObject)
{
    GEO_fn_vDestroyMatrix(hOldSuperObject->hGlobalMatrix);
    GEO_M_CPAFree(hOldSuperObject);
}

HIE_tdxHandleToSuperObjectTab HIE_fn_p_stCreateSuperObjectTab(long lSize)
{
	struct HIE_tdstSuperObject_* hNewSuperObjectTab = NULL;
	struct HIE_tdstSuperObject_* hNewSuperObject;
	long lIndex;

	GEO_M_CPAMalloc(hNewSuperObjectTab, HIE_tdxHandleToSuperObject, sizeof(struct HIE_tdstSuperObject_)*lSize, E_uwGEONotEnoughtMemory);
	for(hNewSuperObject=hNewSuperObjectTab,lIndex=0;lIndex<lSize;hNewSuperObject++,lIndex++)
	{
		LST2_M_DynamicInitAnchor(hNewSuperObject);
		LST2_M_DynamicInitElement(hNewSuperObject);
		HIE_fn_vSetSuperObjectObjectAndType(hNewSuperObject,NULL,0);
		HIE_fn_vSetSuperObjectBoundingVolume(hNewSuperObject, NULL);
		HIE_fn_vSetSuperObjectDrawMask(hNewSuperObject, GLI_C_lAllIsEnable);

		HIE_M_vSetSuperObjectMember(hNewSuperObject,hGlobalMatrix,GEO_fn_hCreateMatrix());
		POS_fn_vSetIdentityMatrix(HIE_M_xGetSuperObjectMember(hNewSuperObject,hGlobalMatrix));

		HIE_fn_vInvalidateOneGlobalMatrix(hNewSuperObject);
		HIE_M_vSetSuperObjectMember( hNewSuperObject,fTransparenceLevel, MTH_M_xLongToReal(255));

		HIE_fn_vSetSuperObjectExcluLight( hNewSuperObject,0);
	}
	return hNewSuperObjectTab;
}

HIE_tdxHandleToSuperObject HIE_fn_hForceGetSuperObjectNextBrother(HIE_tdxHandleToSuperObject _hSprObj)
{
	if(HIE_fn_bIsSuperObjectValid(_hSprObj))
		return HIE_M_hNextChild(_hSprObj);
	else
		return _hSprObj;
}

HIE_tdxHandleToSuperObject HIE_fn_hForceGetSuperObjectPrevBrother(HIE_tdxHandleToSuperObject _hSprObj)
{
	if(HIE_fn_bIsSuperObjectValid(_hSprObj))
		return HIE_M_hPrevChild(_hSprObj);
	else
		return _hSprObj;
}

/* 0x0045BEF0 */
HIE_tdxHandleToSuperObject HIE_fn_hGetChildNumber(HIE_tdxHandleToSuperObject _hParent, long _lNumber)
{
	HIE_tdxHandleToSuperObject hChild;
	ACP_tdxIndex i;

	LST2_M_DynamicGetElementNumber(_hParent, hChild, _lNumber, i);
	return hChild;
}

void HIE_fn_vInvalidateAllGlobalMatrices(void)
{
	HIE_gs_lCurrentFrame++;
	if(HIE_gs_lCurrentFrame==HIE_C_lCounterNotValid) HIE_gs_lCurrentFrame++;
}

void HIE_fn_vInvalidateOneGlobalMatrix(HIE_tdxHandleToSuperObject _hSprObj)
{

	if (HIE_M_xGetSuperObjectMember(_hSprObj,lLastComputeFrame) == HIE_C_lCounterNotValid)
	{

		return;
	}

	if(HIE_gs_lCurrentFrame!=HIE_C_lCounterNotValid+1)
	{
		HIE_M_vSetSuperObjectMember(_hSprObj,lLastComputeFrame, HIE_gs_lCurrentFrame-1);
	}
	else
	{
		HIE_M_vSetSuperObjectMember(_hSprObj,lLastComputeFrame, HIE_gs_lCurrentFrame-2);
	}
}

void HIE_fn_vInitGlobalMatrixFrameCounter(long lValue)
{
    if (lValue != HIE_C_lCounterNotValid)
        HIE_gs_lCurrentFrame = lValue;
    else
        HIE_gs_lCurrentFrame = lValue + 1;
}

void HIE_fn_vPushMatrix( HIE_tdxHandleToSuperObject _hSprObj )
{
	if(HIE_fn_bIsGlobalMatrixValid(_hSprObj))
	{
		HIE_fn_bStoreMatrix( HIE_M_xGetSuperObjectMember(_hSprObj,hGlobalMatrix) );
	}
	else
	{
		POS_fn_vMulMatrixMatrix(
				HIE_M_xGetSuperObjectMember(_hSprObj,hGlobalMatrix),
				HIE_g_a_hMatrixStack[HIE_g_lNbMatrixInStack-1],
				HIE_M_xGetSuperObjectMember(_hSprObj,hLocalMatrix) );
		HIE_fn_bStoreMatrix( HIE_M_xGetSuperObjectMember(_hSprObj,hGlobalMatrix) );
		HIE_fn_vValidateGlobalMatrix(_hSprObj);
	}
}

/* 0x0045BFF0 */
void HIE_fn_vPopMatrix(void)
{
    HIE_fn_bPopMatrix();
}

void HIE_fn_vPushOnCameraMatrixStack(HIE_tdxHandleToSuperObject _hSprObj)
{
    if (HIE_fn_bPushOnBlendedCameraMatrixStack(_hSprObj))
        return;
	HIE_fn_bPushOnCameraMatrixStack (HIE_M_xGetSuperObjectMember(_hSprObj,hLocalMatrix));
}

/* 0x0045C020 */
void HIE_fn_vPopOnCameraMatrixStack(void)
{
    HIE_fn_bPopOnCameraMatrixStack();
}

void HIE_fn_vComputeNewRelativeMatrix(HIE_tdxHandleToSuperObject _hSprObj)
{
    POS_tdstCompletePosition stLocalMatrix;

    POS_fn_vInvertMatrix(&stLocalMatrix, HIE_M_xGetSuperObjectMember(HIE_M_hGetSuperObjectFather(_hSprObj),hGlobalMatrix));
    POS_fn_vMulMatrixMatrix(HIE_M_xGetSuperObjectMember(_hSprObj, hLocalMatrix), &stLocalMatrix, HIE_M_xGetSuperObjectMember(_hSprObj, hGlobalMatrix));
}

void HIE_fn_vComputeNewRelativeScaleMatrix(HIE_tdxHandleToSuperObject _hSprObj)
{
    HIE_fn_vComputeNewRelativeMatrix(_hSprObj);
}

void HIE_fn_vChangeFather(HIE_tdxHandleToSuperObject _hSprObj,
                          HIE_tdxHandleToSuperObject _hNewFather,
                          ACP_tdxBool _bAtHead)
{
	HIE_M_vIsolate(_hSprObj);
  if ( _bAtHead )
  {
	HIE_fn_vSuperObjectAddHead(_hNewFather, _hSprObj);
  }
  else
  {
	HIE_fn_vSuperObjectAddTail(_hNewFather, _hSprObj);
  }
	HIE_fn_vComputeNewRelativeScaleMatrix(_hSprObj);
}

void HIE_fn_vRefreshHierarchy(HIE_tdxHandleToSuperObject _hSprObj)
{
	ACP_tdxIndex i;
	HIE_tdxHandleToSuperObject hChild;

	HIE_fn_vPushMatrix (_hSprObj);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
		HIE_fn_vRefreshHierarchy(hChild);

	HIE_fn_vPopMatrix ();
}

void HIE_fn_vInvalidateHierarchy(HIE_tdxHandleToSuperObject _hSprObj)
{
	ACP_tdxIndex i;
	HIE_tdxHandleToSuperObject hChild;

	HIE_fn_vInvalidateOneGlobalMatrix(_hSprObj);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
		HIE_fn_vInvalidateHierarchy(hChild);
}

void HIE_fn_vSetMagnetModification(HIE_tdstSuperObject *_hSprObj, unsigned char _xModified)
{
    if (_xModified != 0)
        _hSprObj->ulFlags |= HIE_C_Flag_MagnetModification;
    else
        _hSprObj->ulFlags &= ~HIE_C_Flag_MagnetModification;
}

unsigned char HIE_fn_bGetMagnetModification(HIE_tdstSuperObject *_hSprObj)
{
    return (_hSprObj->ulFlags & HIE_C_Flag_MagnetModification) != 0;
}

