#define D_Micro_StructureDefine
#define D_Micro_VariableDefine

#include "GAM/STRUCTUR/MemGame.h"
#include <string.h>
#include "GAM.h"
#include "SND/SND.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "MEC.h"
#include "MEC/DNMRepor.h"
#include "SND/sndreal.h"

#include "GAM/Actions/MS_Micro.h"
#include "GAM/InitEnum.h"

long RetMicroSonoreFILTRE(SND_tdxHandle indice)
{
   (void)indice;
   return 0;
}

#include "SND/sound3D.h"

#include "ERM/CpaError.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"

#include "GAM/ZeMem.h"

void __cdecl fn_vAddMicro(struct tdstEngineObject_ *hEngObj);

/* 0x00412410 */
unsigned long fn_ulMicroSizeOf()
{
   return(sizeof(struct tdstMicro_));
}

void fn_vMicroAlloc(struct tdstEngineObject_ *p_stObject)
{
	MTH3D_tdstVector stI, stJ, stK;

	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_Micro!=NULL)
		M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

	p_stObject->h_Micro = fn_h_MicroRealAlloc();

	MTH3D_M_vSetVectorElements(&stJ, MTH_C_MinusONE, MTH_C_ZERO, MTH_C_ZERO);
	MTH3D_M_vSetBaseKVector(&stK);
	if (p_stObject -> h_Cineinfo != NULL)
	{

		MTH3D_M_vSetVectorElements(&stI, MTH_C_ZERO, MTH_C_MinusONE, MTH_C_ZERO);
	}
	else
	{

		MTH3D_M_vSetVectorElements(&stI, MTH_C_ZERO, MTH_C_ONE, MTH_C_ZERO);
	}
	POS_fn_vSetRotationMatrix(p_stObject->h_Micro->hMicroMatrix, &stI, &stJ, &stK);

}

/* 0x00411280 */
MS_tdxHandleToMicro fn_h_MicroRealAlloc()
{
   MS_tdxHandleToMicro h_MS_Micro;

   h_MS_Micro = (MS_tdxHandleToMicro)M_p_GameMallocInHLM(fn_ulMicroSizeOf());
   h_MS_Micro->hMicroMatrix = GEO_fn_hCreateMatrix();
   return(h_MS_Micro);
}

/* 0x004111A0 */
void __cdecl fn_vMicroFree(struct tdstEngineObject_ *p_stObject)
{
   if (p_stObject==NULL)
      M_GameFatalError(E_uwGameMiniStructObjectNull);

   if (p_stObject->h_Micro==NULL)
      M_GameFatalError(E_uwGameMiniStructNull);

   M_GameFreeInHLM(p_stObject->h_Micro);
}

/* 0x00411320 */
void fn_vMicroInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit)
{
   if (p_stObject==NULL)
      M_GameFatalError(E_uwGameMiniStructObjectNull);

   if (p_stObject->h_Micro==NULL)
      M_GameFatalError(E_uwGameMiniStructNull);

   switch(eObjectInit)
   {
    case OTI_WhenGameStart:
     break;
    case OTI_MapLoaded:
     if (fn_bMicroGetActivationFlag(p_stObject->h_Micro))
      fn_vAddMicro(p_stObject);
     break;
    case OTI_ReinitTheMap:
    case OTI_AlwaysCreated:
    case OTI_PlayerDead:
    case OTI_LoadSavedGame:
     break;
   }
}

void fn_vMicroDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
   if (p_stObject==NULL)
      M_GameFatalError(E_uwGameMiniStructObjectNull);

   if (p_stObject->h_Micro==NULL)
      M_GameFatalError(E_uwGameMiniStructNull);

   switch(eObjectInit)
   {
    case OTI_ReinitTheMap:
     break;
    case OTI_MapLoaded:
     break;
  		case OTI_AlwaysCreated:
    case OTI_PlayerDead:
     break;
	default:
     break;
   }
}

/* 0x00411420 */
void fn_vMicroCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc)
{

   memcpy(_p_stObjectDest->h_Micro,_p_stObjectSrc->h_Micro,fn_ulMicroSizeOf());
}

/* 0x00411450 */
struct tdstEngineObject_ * fn_hReturnHandleMicroFromIndex(SND_tdxHandle lIndex)
{
   MIC_tdxHandleToMicro hMicro;
   int i;

   LST2_M_DynamicForEachElementOf(&(g_stIndexMicrosList.hMicrosList),hMicro,i)
   {
      if( ((tdstIndexMicros*)hMicro)->lIndex == lIndex )
         return( ((tdstIndexMicros*)hMicro)->hMicroObj );
   }
   return NULL;
}

/* 0x00411470 */
long __cdecl RetMicroSonoreX(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;
    struct tdstEngineObject_ *p_Object = fn_hReturnHandleMicroFromIndex(indice);
    struct HIE_tdstSuperObject_ *hSuperObj = M_GetSuperObject(p_Object);
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj), &stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xX));
}
long __cdecl RetMicroSonoreY(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;
    struct tdstEngineObject_ *p_Object = fn_hReturnHandleMicroFromIndex(indice);
    struct HIE_tdstSuperObject_ *hSuperObj = M_GetSuperObject(p_Object);
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj), &stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xY));
}
long __cdecl RetMicroSonoreZ(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;
    struct tdstEngineObject_ *p_Object = fn_hReturnHandleMicroFromIndex(indice);
    struct HIE_tdstSuperObject_ *hSuperObj = M_GetSuperObject(p_Object);
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj), &stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xZ));
}

/* 0x00411530 */
long __cdecl RetMicroSonoreVX(SND_tdxHandle indice)
{
	struct tdstEngineObject_	*p_Object;
	HIE_tdxHandleToSuperObject	hSuperObj;
	DNM_tdstDynamics			*p_stDynamics;
	MTH_tdxReal					xResult = MTH_C_ZERO;

	p_Object  = fn_hReturnHandleMicroFromIndex(indice);
	if (p_Object)
	{
		hSuperObj = M_GetSuperObject( p_Object );
		if( !M_GetMSHandle(hSuperObj,Dynam) )
			return 0;
		if( (p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle(hSuperObj,Dynam))) == NULL )
			return 0;

		if (DNM_M_lDynamicsGetObjectType(p_stDynamics)==DNM_eCamera)
		{
			MTH_tdxReal xInvDTInSecond;

			xInvDTInSecond = MTH_M_xDiv(MTH_M_xConstFloatToReal(1000.f),MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime));

			xResult = MTH_M_xMul(MTH3D_M_xGetXofVector(DNM_M_p_stReportGetLastMove(DNM_M_p_stDynamicsGetReport(p_stDynamics))),xInvDTInSecond);
		}
		else
		{
			xResult = MTH3D_M_xGetXofVector(DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));
		}
	}

	if(xResult>MTH_M_xConstFloatToReal(32000.0f))
		xResult=MTH_M_xConstFloatToReal(32000.0f);
	if(xResult<MTH_M_xConstFloatToReal(-32000.0f))
		xResult=MTH_M_xConstFloatToReal(-32000.0f);

	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xResult));
}

long __cdecl RetMicroSonoreVY(SND_tdxHandle indice)
{
	struct tdstEngineObject_	*p_Object;
	HIE_tdxHandleToSuperObject	hSuperObj;
	DNM_tdstDynamics			*p_stDynamics;
	MTH_tdxReal					xResult = MTH_C_ZERO;

	p_Object  = fn_hReturnHandleMicroFromIndex(indice);
	if (p_Object)
	{
		hSuperObj = M_GetSuperObject( p_Object );
		if( !M_GetMSHandle(hSuperObj,Dynam) )
			return 0;
		if( (p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle(hSuperObj,Dynam))) == NULL )
			return 0;

		if (DNM_M_lDynamicsGetObjectType(p_stDynamics)==DNM_eCamera)
		{
			MTH_tdxReal xInvDTInSecond;

			xInvDTInSecond = MTH_M_xDiv(MTH_M_xConstFloatToReal(1000.f),MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime));

			xResult = MTH_M_xMul(MTH3D_M_xGetYofVector(DNM_M_p_stReportGetLastMove(DNM_M_p_stDynamicsGetReport(p_stDynamics))),xInvDTInSecond);
		}
		else
		{
			xResult = MTH3D_M_xGetYofVector(DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));
		}
	}

	if(xResult>MTH_M_xConstFloatToReal(32000.0f))
		xResult=MTH_M_xConstFloatToReal(32000.0f);
	if(xResult<MTH_M_xConstFloatToReal(-32000.0f))
		xResult=MTH_M_xConstFloatToReal(-32000.0f);

	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xResult));
}

long __cdecl RetMicroSonoreVZ(SND_tdxHandle indice)
{
	struct tdstEngineObject_	*p_Object;
	HIE_tdxHandleToSuperObject	hSuperObj;
	DNM_tdstDynamics			*p_stDynamics;
	MTH_tdxReal					xResult = MTH_C_ZERO;

	p_Object  = fn_hReturnHandleMicroFromIndex(indice);
	if (p_Object)
	{
		hSuperObj = M_GetSuperObject( p_Object );
		if( !M_GetMSHandle(hSuperObj,Dynam) )
			return 0;
		if( (p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle(hSuperObj,Dynam))) == NULL )
			return 0;

		if (DNM_M_lDynamicsGetObjectType(p_stDynamics)==DNM_eCamera)
		{
			MTH_tdxReal xInvDTInSecond;

			xInvDTInSecond = MTH_M_xDiv(MTH_M_xConstFloatToReal(1000.f),MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime));

			xResult = MTH_M_xMul(MTH3D_M_xGetZofVector(DNM_M_p_stReportGetLastMove(DNM_M_p_stDynamicsGetReport(p_stDynamics))),xInvDTInSecond);
		}
		else
		{
			xResult = MTH3D_M_xGetZofVector(DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));
		}
	}

	if(xResult>MTH_M_xConstFloatToReal(32000.0f))
		xResult=MTH_M_xConstFloatToReal(32000.0f);
	if(xResult<MTH_M_xConstFloatToReal(-32000.0f))
		xResult=MTH_M_xConstFloatToReal(-32000.0f);

	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xResult));
}

/* 0x00411770 */
long __cdecl RetMicroSonoreDNX(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xX,stW1.xX),MTH_M_xMul(stV2.xX,stW1.xY)),
		MTH_M_xMul(stV3.xX,stW1.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

long __cdecl RetMicroSonoreDNY(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xY,stW1.xX),MTH_M_xMul(stV2.xY,stW1.xY)),
		MTH_M_xMul(stV3.xY,stW1.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

long __cdecl RetMicroSonoreDNZ(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xZ,stW1.xX),MTH_M_xMul(stV2.xZ,stW1.xY)),
		MTH_M_xMul(stV3.xZ,stW1.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

long __cdecl RetMicroSonoreDTX(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xX,stW2.xX),MTH_M_xMul(stV2.xX,stW2.xY)),
		MTH_M_xMul(stV3.xX,stW2.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

long __cdecl RetMicroSonoreDTY(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xY,stW2.xX),MTH_M_xMul(stV2.xY,stW2.xY)),
		MTH_M_xMul(stV3.xY,stW2.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

long __cdecl RetMicroSonoreDTZ(SND_tdxHandle indice)
{
	MTH3D_tdstVector stV1,stV2,stV3,stW1,stW2,stW3;
	HIE_tdxHandleToSuperObject hSuperObj;
	POS_tdstCompletePosition *pMatrix1,*pMatrix2;
	MTH_tdxReal xN;

	hSuperObj = M_GetSuperObject( fn_hReturnHandleMicroFromIndex(indice) );
	pMatrix1=HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj);
	pMatrix2=M_GetMSHandle(hSuperObj,Micro)->hMicroMatrix;
	POS_fn_vGetRotationMatrix(pMatrix1,&stV1,&stV2,&stV3);
	POS_fn_vGetRotationMatrix(pMatrix2,&stW1,&stW2,&stW3);
	xN=MTH_M_xAdd(
		MTH_M_xAdd(
			MTH_M_xMul(stV1.xZ,stW2.xX),MTH_M_xMul(stV2.xZ,stW2.xY)),
		MTH_M_xMul(stV3.xZ,stW2.xZ));
	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(xN));
}

/* 0x00411AD0 */
void __cdecl fn_vAddMicro(struct tdstEngineObject_ *hEngObj)
{
   MIC_tdxHandleToMicro hMicro;

   hMicro = (MIC_tdxHandleToMicro)M_p_GameMallocInHLM(sizeof(tdstIndexMicros));
   LST2_M_DynamicInitElement(hMicro);
   ((tdstIndexMicros *)hMicro)->lIndex = SND_fn_lCreateMicroSound();
   ((tdstIndexMicros *)hMicro)->hMicroObj = hEngObj;
   LST2_M_DynamicAddTail(&g_stIndexMicrosList.hMicrosList,hMicro);
   hEngObj->h_Micro->bIsActive = TRUE;
}

/* 0x00411B80 */
void fn_vRemoveAllMicros()
{
   MIC_tdxHandleToMicro hMicro,hNextElement;
   long lI;

   LST2_M_DynamicForEachMovingElementOf( &g_stIndexMicrosList.hMicrosList,hMicro,hNextElement,lI )
   {
      SND_fn_vDestroyMicroSound( hMicro->lIndex );
      LST2_M_DynamicIsolate( hMicro );

   }
   LST2_M_DynamicInitAnchor( &g_stIndexMicrosList.hMicrosList );
}

/* 0x00411c20 */
void __cdecl fn_vInitMicrosFunction(void)
{
   tdstAllRetMicroSound st_pfnRetMicroSound;

   memset(&st_pfnRetMicroSound,0,sizeof(st_pfnRetMicroSound));
   st_pfnRetMicroSound.X=RetMicroSonoreX;
   st_pfnRetMicroSound.Y=RetMicroSonoreY;
   st_pfnRetMicroSound.Z=RetMicroSonoreZ;
   st_pfnRetMicroSound.VX=RetMicroSonoreVX;
   st_pfnRetMicroSound.VY=RetMicroSonoreVY;
   st_pfnRetMicroSound.VZ=RetMicroSonoreVZ;
   st_pfnRetMicroSound.DNX=RetMicroSonoreDNX;
   st_pfnRetMicroSound.DNY=RetMicroSonoreDNY;
   st_pfnRetMicroSound.DNZ=RetMicroSonoreDNZ;
   st_pfnRetMicroSound.DTX=RetMicroSonoreDTX;
   st_pfnRetMicroSound.DTY=RetMicroSonoreDTY;
   st_pfnRetMicroSound.DTZ=RetMicroSonoreDTZ;
   st_pfnRetMicroSound.Filtre=RetMicroSonoreFILTRE;

   SND_fn_vSetRetMicroSound(&st_pfnRetMicroSound);
   LST2_M_DynamicInitAnchor(&g_stIndexMicrosList.hMicrosList);
}

/* 0x00411CC0 */
struct tdstEngineObject_ * fn_p_stGetFirstEngineObjectInMicroList(void)
{
   MIC_tdxHandleToMicro hMicroElement;

   hMicroElement = LST2_M_DynamicGetFirstElement(&g_stIndexMicrosList.hMicrosList);
   if( hMicroElement )
      return( hMicroElement->hMicroObj );
   else
      return NULL;
}

/* 0x00411CD0 */
void GAM_fn_vChangeCharacterForMicro(HIE_tdxHandleToSuperObject _hCharacter)
{
   LST2_M_DynamicGetFirstElement(&g_stIndexMicrosList.hMicrosList)->hMicroObj = (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(_hCharacter);
}
