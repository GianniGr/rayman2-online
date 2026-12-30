#define D_MSLight_StructureDefine
#include <string.h>
#include "GAM.h"
#include "HIE/HieSpObj.h"
#include "SPO.h"
#include "POS.h"
#include "GAM/ToolMatr.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "GEO/GeoObj.h"
#include "GLI/light.h"
#include "MEC.h"
#include "SAI/SAI.h"
#include "ERM/CpaError.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GEO/Element.h"
#include "GLI/Material.h"

#include "GAM/ZeMem.h"

#include "GAM/Actions/MSlight.h"

MTH_tdxReal __cdecl fn_xMSLightGetOffsetY(MS_tdxHandleToMSLight h_MSLight)
{
    return((h_MSLight->stOffsetVect).xY);
}
MTH_tdxReal __cdecl fn_xMSLightGetOffsetZ(MS_tdxHandleToMSLight h_MSLight)
{
    return((h_MSLight->stOffsetVect).xZ);
}

#define C_Light_SAIInitFlags ((SAI_tdeFlags)0x32)

#include "GLI/light_st.h"

void __cdecl fn_vLightSavedValueSAI(MS_tdxHandleToMSLight _h_MSLight)
{
}

#include "GEO/color.h"

#include "SCT/SectExt.h"

#include "GLI/Object.h"

static unsigned char g_bShowLight;   /* 0x004A7090 */

/* 0x00407AA0 */
GLI_tdstLight *fn_p_stMSLightGetLight(MS_tdxHandleToMSLight h_MSLight)
{
    return(h_MSLight->p_stLight);
}

/* 0x004159A0 */
unsigned long __cdecl fn_ulLightSizeOf(void)
{
 return(sizeof(struct tdstMSLight_));
}

/* 0x004159B0 */
void __cdecl fn_vLightAlloc(struct tdstEngineObject_ *p_stObject)
{
 if (p_stObject==NULL)
  M_GameFatalError(E_uwGameMiniStructObjectNull);

 if (p_stObject->h_MSLight!=NULL)
  M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

 p_stObject->h_MSLight = fn_h_LightRealAlloc();
 fn_vLightInitValueSAI(p_stObject->h_MSLight);
}

MS_tdxHandleToMSLight __cdecl fn_h_LightRealAlloc(void)
{
	MS_tdxHandleToMSLight h_MSLight;

	h_MSLight = (MS_tdxHandleToMSLight)M_p_GameMallocInHLM(fn_ulLightSizeOf());

	fn_vMSLightSetGiroAngle(h_MSLight,0);
	fn_vMSLightSetOffset(h_MSLight,0,0,0);
	fn_vMSCreateLightWithType(h_MSLight,1);

	h_MSLight->hLightInSector = SECT_fn_hCreateElementLstDNMLights();
	return(h_MSLight);
}

/* 0x00415A80 */
void __cdecl fn_vLightFree(struct tdstEngineObject_ *p_stObject)
{
 if (p_stObject==NULL)
  M_GameFatalError(E_uwGameMiniStructObjectNull);

 if (p_stObject->h_MSLight==NULL)
  M_GameFatalError(E_uwGameMiniStructNull);

 fn_vLightFreeInitValueSAI(p_stObject->h_MSLight);
 M_GameFreeInHLM(p_stObject->h_MSLight);
}

/* 0x00415B10 */
void __cdecl fn_vLightInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	POS_tdstCompletePosition *p_stMatrix,stMatrix2;
	HIE_tdxHandleToSuperObject  hSuperObjFather;

	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_MSLight==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	switch(eObjectInit)
	{
	case OTI_MapLoaded:
		fn_vLightInitValueSAI(p_stObject->h_MSLight);
		fn_vLightSavedValueSAI(p_stObject->h_MSLight);
	case OTI_WhenGameStart:
		if (GLI_lGetLightType(fn_p_stMSLightGetLight(p_stObject->h_MSLight))!=GLI_C_lHotSpotLight)
		{
			p_stObject->h_MSLight->p_stVisuLight=fn_pCreateSphere(fn_xMSLightGetOffsetX(p_stObject->h_MSLight),fn_xMSLightGetOffsetY(p_stObject->h_MSLight),fn_xMSLightGetOffsetZ(p_stObject->h_MSLight),MTH_M_xConstFloatToReal(0.2f));
		}
		else
		{
			p_stObject->h_MSLight->p_stVisuLight=fn_pCreateCone(fn_xMSLightGetOffsetX(p_stObject->h_MSLight),fn_xMSLightGetOffsetY(p_stObject->h_MSLight),fn_xMSLightGetOffsetZ(p_stObject->h_MSLight),MTH_C_ONE);
		}

	case OTI_AlwaysCreated:
	case OTI_PlayerDead:
	case OTI_ReinitTheMap:
	case OTI_LoadSavedGame:

		hSuperObjFather=M_GetSuperObject(p_stObject);
		if (hSuperObjFather!=NULL)
		{
			p_stMatrix=HIE_fn_hGetSuperObjectMatrix(hSuperObjFather);

			POS_fn_vInvertIsoMatrix(&stMatrix2,p_stMatrix);
			POS_fn_vNormalizeMatrix(&stMatrix2);
			GLI_xSetLightMatrix ( fn_p_stMSLightGetLight(p_stObject->h_MSLight) , &stMatrix2);
		}
		break;
	}
}

/* 0x00415CA0 */
void __cdecl fn_vLightInitValueSAI(MS_tdxHandleToMSLight _h_MSLight)
{
    GLI_vStoreLightForInit(_h_MSLight->p_stLight,SAI_eInitWhenPlayerDead|SAI_eInitWhenReinitTheMap|SAI_eInitWhenMapLoaded);
    SAI_fn_bInsertMTHVectorInTable((void *)&_h_MSLight->stOffsetVect, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHVectorInTable((void *)&_h_MSLight->stAngle, C_Light_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void *)&_h_MSLight->bPulsing, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->xStepPulse, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->xMaxRangePulse, C_Light_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void *)&_h_MSLight->bLocalLight, C_Light_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void *)&_h_MSLight->bOnlyLocalLight, C_Light_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void *)&_h_MSLight->bGiroPhare, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->xStepGiro, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->xGiroAngle, C_Light_SAIInitFlags);
    SAI_fn_bInsertArrayInTable (& _h_MSLight -> p_stLight -> xInter_Min_Pos , sizeof (MTH3D_tdstVector) , C_Light_SAIInitFlags);
    SAI_fn_bInsertArrayInTable (& _h_MSLight -> p_stLight -> xInter_Max_Pos , sizeof (MTH3D_tdstVector) , C_Light_SAIInitFlags);
    SAI_fn_bInsertArrayInTable (& _h_MSLight -> p_stLight -> xExter_Min_Pos , sizeof (MTH3D_tdstVector) , C_Light_SAIInitFlags);
    SAI_fn_bInsertArrayInTable (& _h_MSLight -> p_stLight -> xExter_Max_Pos , sizeof (MTH3D_tdstVector) , C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->p_stLight->xIntensity_Min, C_Light_SAIInitFlags);
    SAI_fn_bInsertMTHRealInTable((void *)&_h_MSLight->p_stLight->xIntensity_Max, C_Light_SAIInitFlags);
}

/* 0x00415DC0 */
void __cdecl fn_vLightFreeInitValueSAI(MS_tdxHandleToMSLight _h_MSLight)
{
    GLI_vRemoveLightForInit(_h_MSLight->p_stLight, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->stOffsetVect, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->stAngle, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->bPulsing, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->xStepPulse, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->xMaxRangePulse, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->bLocalLight, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->bOnlyLocalLight, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->bGiroPhare, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->xStepGiro, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->xGiroAngle, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xInter_Min_Pos, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xInter_Max_Pos, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xExter_Min_Pos, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xExter_Max_Pos, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xIntensity_Min, C_Light_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&_h_MSLight->p_stLight->xIntensity_Max, C_Light_SAIInitFlags);
}

/* 0x00415EE0 */
void __cdecl fn_vLightDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_MSLight==NULL)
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

/* 0x00415F50 */
void __cdecl fn_vLightCopyClone(struct tdstEngineObject_ *_p_stObjectDest, struct tdstEngineObject_ *_p_stObjectSrc)
{
    GLI_tdstLight *p_stLight;
    SECT_tdxHandleOfElementLstDNMLights hLightInSector;

    p_stLight      = fn_p_stMSLightGetLight(_p_stObjectDest->h_MSLight);
    hLightInSector = fn_hMSLightGetLightNodeInSector(_p_stObjectDest->h_MSLight);

    memcpy(_p_stObjectDest->h_MSLight, _p_stObjectSrc->h_MSLight, fn_ulLightSizeOf());

    fn_vMSLightSetLight(_p_stObjectDest->h_MSLight, p_stLight);
    GLI_vCopyLight(fn_p_stMSLightGetLight(_p_stObjectDest->h_MSLight),
                   fn_p_stMSLightGetLight(_p_stObjectSrc->h_MSLight));
    fn_vMSLightSetLightNodeInSector(_p_stObjectDest->h_MSLight, hLightInSector);
}
/* 0x00415FE0 */
SECT_tdxHandleOfElementLstDNMLights fn_hMSLightGetLightNodeInSector(MS_tdxHandleToMSLight _hMSLight)
{
   return _hMSLight->hLightInSector;
}
/* 0x00415FF0 */
void fn_vMSLightSetLightNodeInSector(MS_tdxHandleToMSLight _hMSLight,SECT_tdxHandleOfElementLstDNMLights _hLightNode)
{
   _hMSLight->hLightInSector = _hLightNode;
}
void __cdecl fn_vMSLightSetTypeOfLight(MS_tdxHandleToMSLight h_MSLight, long lTypeOfLight)     { GLI_vSetLightType(fn_p_stMSLightGetLight(h_MSLight), lTypeOfLight); }  /* 0x00416000 */
unsigned char fn_ucMSLightGetOnOff(MS_tdxHandleToMSLight h_MSLight)                                                                 /* 0x00416020 */
{
 long lOnOff;

 GLI_xGetLightState(fn_p_stMSLightGetLight(h_MSLight),&lOnOff);
 return ((unsigned char)lOnOff);
}

void __cdecl fn_vMSLightSetOnOff(MS_tdxHandleToMSLight h_MSLight, unsigned char ucOnOff)        { GLI_xSetLightState(fn_p_stMSLightGetLight(h_MSLight), ucOnOff); }   /* 0x00416040 */

void __cdecl fn_vMSCreateLightWithType(MS_tdxHandleToMSLight h_MSLight, long lTypeOfLight)
{
    GLI_xCreateLight(fn_pp_stMSLightGetLight(h_MSLight), lTypeOfLight);
}

MTH_tdxReal __cdecl fn_xMSLightGetFar(MS_tdxHandleToMSLight h_MSLight)                                                                                      /* 0x00416090 */
{
    MTH_tdxReal xFar,xNear;

    GLI_vGetLightNearFar(fn_p_stMSLightGetLight(h_MSLight), &xNear, &xFar);
    return xFar;
}
void __cdecl fn_vMSLightSetNearFar(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xNear, MTH_tdxReal xFar)                                                    /* 0x004160C0 */
{
    GLI_vSetLightNearFar(fn_p_stMSLightGetLight(h_MSLight), xNear, xFar);
}

void __cdecl fn_vMSLightSetLittleAlpha(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xLittleAlpha)                                                                 /* 0x004160F0 */
{
    MTH_tdxReal xLittleIni, xBigIni;
    GLI_vGetLightAlphas(fn_p_stMSLightGetLight(h_MSLight), &xLittleIni, &xBigIni);
    GLI_vSetLightAlphas(fn_p_stMSLightGetLight(h_MSLight), xLittleAlpha, xBigIni);
}
void __cdecl fn_vMSLightSetBigAlpha(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xBigAlpha)                                                                    /* 0x00416140 */
{
    MTH_tdxReal xLittleIni, xBigIni;
    GLI_vGetLightAlphas(fn_p_stMSLightGetLight(h_MSLight), &xLittleIni, &xBigIni);
    GLI_vSetLightAlphas(fn_p_stMSLightGetLight(h_MSLight), xLittleIni, xBigAlpha);
}
void __cdecl fn_vMSLightSetColor(MS_tdxHandleToMSLight h_MSLight, GEO_tdstColor *p_stColor)   { GLI_xSetLightColor(fn_p_stMSLightGetLight(h_MSLight), p_stColor); } /* 0x00416190 */
void __cdecl fn_vMSLightSetColorRGBA(MS_tdxHandleToMSLight h_MSLight, GEO_tdxColorValue xR, GEO_tdxColorValue xG, GEO_tdxColorValue xB, GEO_tdxColorValue xA)                                               /* 0x004161B0 */
{
    GEO_tdstColor stColor;

    stColor.xR = xR;
    stColor.xG = xG;
    stColor.xB = xB;
    stColor.xA = xA;
    fn_vMSLightSetColor(h_MSLight, &stColor);
}
/* 0x004161F0 */
GLI_tdstLight **__cdecl fn_pp_stMSLightGetLight(MS_tdxHandleToMSLight h_MSLight)
{
    return(&(h_MSLight->p_stLight));
}
/* 0x00416200 */
void __cdecl fn_vMSLightSetLight(MS_tdxHandleToMSLight h_MSLight, GLI_tdstLight *p_stLight)
{
    h_MSLight->p_stLight = p_stLight;
}

/* 0x00416210 */
void fn_vMSLightSetLocalLight(MS_tdxHandleToMSLight h_MSLight,unsigned char bLocalLight) {
 h_MSLight->bLocalLight=bLocalLight;
}
/* 0x00416220 */
unsigned char fn_bMSLightGetLocalLight(MS_tdxHandleToMSLight h_MSLight) {
 return(h_MSLight->bLocalLight);
}
/* 0x00416230 */
void fn_vMSLightSetOnlyLocalLight(MS_tdxHandleToMSLight h_MSLight,unsigned char bOnlyLocalLight) {
 h_MSLight->bOnlyLocalLight=bOnlyLocalLight;
}
/* 0x00416240 */
unsigned char fn_bMSLightGetOnlyLocalLight(MS_tdxHandleToMSLight h_MSLight) {
 return(h_MSLight->bOnlyLocalLight);
}
void __cdecl fn_vMSLightSetGiroPhare(MS_tdxHandleToMSLight h_MSLight, unsigned char bOnOff, MTH_tdxReal xStep) /* 0x00416250 */
{
    h_MSLight->bGiroPhare = bOnOff;
    h_MSLight->xStepGiro  = xStep;
}
/* 0x00416270 */
unsigned char fn_bMSLightGetGiroPhare(MS_tdxHandleToMSLight h_MSLight)
{
 return(h_MSLight->bGiroPhare);
}
MTH_tdxReal   __cdecl fn_xMSLightGetGiroStep(MS_tdxHandleToMSLight h_MSLight)                  { return(h_MSLight->xStepGiro); }         /* 0x00416280 */
void          __cdecl fn_vMSLightSetGiroAngle(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xAngle)  { h_MSLight->xGiroAngle=xAngle; }           /* 0x00416290 */
MTH_tdxReal   __cdecl fn_xMSLightGetGiroAngle(MS_tdxHandleToMSLight h_MSLight)                 { return(h_MSLight->xGiroAngle); }        /* 0x004162A0 */
void __cdecl fn_vMSLightSetPulse(MS_tdxHandleToMSLight h_MSLight, unsigned char bOnOff, MTH_tdxReal xStep, MTH_tdxReal xMaxRange) /* 0x004162B0 */
{
    h_MSLight->bPulsing=bOnOff;
    h_MSLight->xStepPulse=xStep;
    h_MSLight->xMaxRangePulse=xMaxRange;
}
/* 0x004162D0 */
unsigned char fn_bMSLightGetPulse(MS_tdxHandleToMSLight h_MSLight)
{
 return(h_MSLight->bPulsing);
}
MTH_tdxReal   __cdecl fn_xMSLightGetPulseStep(MS_tdxHandleToMSLight h_MSLight)                 { return(h_MSLight->xStepPulse); }        /* 0x004162E0 */
void          __cdecl fn_xMSLightSetPulseStep(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xStep)  { h_MSLight->xStepPulse=xStep; }           /* 0x004162F0 */
MTH_tdxReal   __cdecl fn_xMSLightGetPulseMaxRange(MS_tdxHandleToMSLight h_MSLight)             { return(h_MSLight->xMaxRangePulse); }    /* 0x00416300 */
/* 0x00416310 */
void __cdecl fn_vMSLightSetOffset(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    MTH3D_M_vSetXofVector(&h_MSLight->stOffsetVect,xX);
    MTH3D_M_vSetYofVector(&h_MSLight->stOffsetVect,xY);
    MTH3D_M_vSetZofVector(&h_MSLight->stOffsetVect,xZ);
}
MTH3D_tdstVector *__cdecl fn_p_stMSLightGetOffset(MS_tdxHandleToMSLight h_MSLight)             { return(&(h_MSLight->stOffsetVect)); }     /* 0x00416330 */
/* 0x00416340 */
MTH_tdxReal __cdecl fn_xMSLightGetOffsetX(MS_tdxHandleToMSLight h_MSLight)
{
    return((h_MSLight->stOffsetVect).xX);
}
void __cdecl fn_vMSLightGetDirection(MS_tdxHandleToMSLight h_MSLight, MTH_tdxReal *p_xX, MTH_tdxReal *p_xY, MTH_tdxReal *p_xZ) /* 0x00416350 */
{
    *p_xX=MTH3D_M_xGetXofVector(&h_MSLight->stAngle);
    *p_xY=MTH3D_M_xGetYofVector(&h_MSLight->stAngle);
    *p_xZ=MTH3D_M_xGetZofVector(&h_MSLight->stAngle);
}

GLI_tdxValue __cdecl fn_xComputeAngleOfPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
   GLI_tdxValue xCos,xSin,xAngle;

   MTH3D_tdstVector p_stI,p_stJ,p_stK;
   POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectMatrix(p_SuperObjPerso),&p_stI,&p_stJ,&p_stK);
   xCos=MTH3D_M_xGetXofVector(&p_stI);
   xSin=MTH3D_M_xGetYofVector(&p_stI);

   if(xCos!=0)
   {
      xAngle=MTH_M_xATan(GLI_M_Div(xSin,xCos));
      if(xCos<0)
         xAngle=MTH_M_xAdd(xAngle,MTH_C_Pi);
      if(xAngle<0)
         xAngle=MTH_M_xAdd(xAngle,MTH_C_2Pi);
      else if(xAngle>=MTH_C_2Pi)
         xAngle=MTH_M_xSub(xAngle,MTH_C_2Pi);
   }
   else
   {
      if(xSin>=0)
         xAngle=(MTH_tdxReal)MTH_C_PiBy2;
      else
         xAngle=MTH_M_xNeg(MTH_C_PiBy2);
   }
   return (xAngle);
}
/* 0x500374 */
void __cdecl fn_vUpdateLight(HIE_tdxHandleToSuperObject hSupObject)
{
    if ((M_GetEngineObject(hSupObject)->h_MSLight)&&(fn_ucMSLightGetOnOff(M_GetEngineObject(hSupObject)->h_MSLight)))
    {
      POS_tdstCompletePosition *p_stMatrix,stMatrix2,stMatrix3;
      POS_tdstCompletePosition stMatrixD;
      MTH3D_tdstVector stDirection;
      MTH3D_tdstVector stTransVect,stOffsetVect;
      static MTH_tdxReal x=0,y=0,z=0;   /* 0x4A7094 */
      static MTH_tdxReal step=MTH_C_Inv5;
      GLI_tdxValue xAnglePerso;

	 xAnglePerso=fn_xComputeAngleOfPerso(hSupObject);
	 p_stMatrix=HIE_fn_hGetSuperObjectGlobalMatrix(hSupObject);
	 GEO_M_vCopyMatrix(&stMatrix2,p_stMatrix);

	 {
		 memcpy(&stOffsetVect,fn_p_stMSLightGetOffset(M_GetEngineObject(hSupObject)->h_MSLight),sizeof(MTH3D_tdstVector));

		 POS_fn_vSetIdentityMatrix(&stMatrix3);
		 POS_fn_vSetTranslationVector(&stMatrix3,&stOffsetVect);
		 fn_vTurnMatrixZ(&stMatrix3,xAnglePerso);
		 POS_fn_vGetTranslationVector(&stMatrix3,&stOffsetVect);

		 POS_fn_vGetTranslationVector(p_stMatrix,&stTransVect);
		 MTH3D_M_vAddVector(&stTransVect,&stTransVect,&stOffsetVect);

		 fn_vMSLightGetDirection(M_GetEngineObject(hSupObject)->h_MSLight,&x,&y,&z);
		 fn_vTurnMatrixZ(&stMatrix2,z);

		 fn_vTurnMatrixX(&stMatrix2,x);
		 if (y)
		 fn_vTurnMatrixY(&stMatrix2,y);

		 POS_fn_vSetTranslationVector( &stMatrix2,&stTransVect);

		 if (g_bShowLight)
		 {
			 MTH3D_M_vSetVectorElements(&stDirection,-1,0,0);
			 POS_fn_vSetIdentityMatrix(&stMatrixD);
			 POS_fn_vSetTranslationVector(&stMatrixD,&stDirection);
			 fn_vTurnMatrixX(&stMatrixD,x);
			 fn_vTurnMatrixY(&stMatrixD,y);
			 fn_vTurnMatrixZ(&stMatrixD,z);
		 }

	 }

	 if (fn_bMSLightGetGiroPhare(M_GetEngineObject(hSupObject)->h_MSLight))
	 {
		y=fn_xMSLightGetGiroAngle(M_GetEngineObject(hSupObject)->h_MSLight);
		fn_vTurnMatrixZ(&stMatrix2,y);

		if (g_bShowLight)
			fn_vTurnMatrixZ(&stMatrixD,y);

		POS_fn_vSetTranslationVector( &stMatrix2,&stTransVect);
		y+=fn_xMSLightGetGiroStep(M_GetEngineObject(hSupObject)->h_MSLight);
		if (y>MTH_C_2Pi)
		{
			y=0;
		}
		fn_vMSLightSetGiroAngle(M_GetEngineObject(hSupObject)->h_MSLight,y);
	 }

	 if (fn_bMSLightGetPulse(M_GetEngineObject(hSupObject)->h_MSLight))
	 {
		 x=fn_xMSLightGetFar(M_GetEngineObject(hSupObject)->h_MSLight);
		 step=fn_xMSLightGetPulseStep(M_GetEngineObject(hSupObject)->h_MSLight);
		 x+=step;
		 if ((x>fn_xMSLightGetPulseMaxRange(M_GetEngineObject(hSupObject)->h_MSLight))||(x<0))
		 {	step=-step;
			x+=2*step;
		 }
		 fn_xMSLightSetPulseStep(M_GetEngineObject(hSupObject)->h_MSLight,step);
		 GLI_vSetLightNearFar(fn_p_stMSLightGetLight(M_GetEngineObject(hSupObject)->h_MSLight),0,x);
	 }

	 GLI_xSetLightMatrix ( fn_p_stMSLightGetLight(M_GetEngineObject(hSupObject)->h_MSLight) , &stMatrix2);

	if (g_bShowLight)
	{
		POS_fn_vGetTranslationVector(&stMatrixD,&stDirection);
		MTH3D_M_vAddVector(&stDirection,&stDirection,fn_p_stMSLightGetOffset(M_GetEngineObject(hSupObject)->h_MSLight));
		GEO_vSetPointOfObject(M_GetEngineObject(hSupObject)->h_MSLight->p_stVisuLight,&stDirection,1);
		GLI_xSendObjectToViewport(&g_stEngineStructure.stViewportAttr,M_GetEngineObject(hSupObject)->h_MSLight->p_stVisuLight,gp_stLight,GLI_C_lAllIsEnable - GLI_C_lIsNotDrawCollideInformation);
	}
    }
}

/* 0x00416940 */
GEO_tdstGeometricObject *__cdecl fn_pCreateSphere(MTH_tdxReal x, MTH_tdxReal y, MTH_tdxReal z, MTH_tdxReal xRadius)
{
	GEO_tdstGeometricObject		*p_stSphere;
	MTH3D_tdstVector			stCenter;
	ACP_tdxHandleOfElement		hElement;
	ACP_tdxHandleOfMaterial		hMaterial;

	GEO_tdstColor				stColor;
	GMT_tdxHandleToGameMaterial hGameMaterial;

	GEO_vCreateGeometricObject(&p_stSphere,1,1);
	MTH3D_M_vSetVectorElements(&stCenter,x,y,z);
	GEO_vSetPointOfObject(p_stSphere,&stCenter,0);

	GEO_vCreateElementSpheres(p_stSphere,&hElement,1);
	GEO_vSetCenterPointOfIndexedSphere(p_stSphere,hElement,0,0);
	GEO_vSetRadiusOfIndexedSphere(p_stSphere,hElement,0,xRadius);

	hGameMaterial = GMT_fn_hCreateGameMaterial();
	GLI_xCreateMaterial(&hMaterial);
	GMT_fn_vSetVisualMaterial(hGameMaterial, hMaterial);

	stColor.xR=(GEO_tdxColorValue)0.100000;
	stColor.xG=(GEO_tdxColorValue)0.100000;
	stColor.xB=(GEO_tdxColorValue)0.100000;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialAmbientCoef(hMaterial,&stColor);

	stColor.xR=(GEO_tdxColorValue)0.700000;
	stColor.xG=(GEO_tdxColorValue)0.700000;
	stColor.xB=(GEO_tdxColorValue)0.700000;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialDiffuseCoef(hMaterial,&stColor);

	stColor.xR=(GEO_tdxColorValue)0.7;
	stColor.xG=(GEO_tdxColorValue)0.7;
	stColor.xB=(GEO_tdxColorValue)0.7;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialSpecularCoef(hMaterial,0,&stColor);

	stColor.xR=(GEO_tdxColorValue)0.8;
	stColor.xG=(GEO_tdxColorValue)0.8;
	stColor.xB=(GEO_tdxColorValue)0.8;
	stColor.xA=(GEO_tdxColorValue)-4e+8;
	GLI_xSetMaterialColor(hMaterial,&stColor);

	GLI_xSetMaterialType(hMaterial,2042);

	GEO_vSetGameMaterialOfIndexedSphere (p_stSphere,hElement,0,hGameMaterial);
	GEO_vSetMaterialOfIndexedSphere (p_stSphere,hElement,0,hMaterial);
	GEO_vEndModifyObject(p_stSphere);

	return p_stSphere;
}

/* 0x00416B10 */
GEO_tdstGeometricObject *__cdecl fn_pCreateCone(MTH_tdxReal xS, MTH_tdxReal yS, MTH_tdxReal zS, MTH_tdxReal xRadius)
{
	GEO_tdstGeometricObject		*p_stSphere;
	MTH3D_tdstVector			stCenter;
	ACP_tdxHandleOfElement		hElement;
	ACP_tdxHandleOfMaterial		hMaterial;

	GEO_tdstColor				stColor;
	GMT_tdxHandleToGameMaterial hGameMaterial;

	GEO_vCreateGeometricObject(&p_stSphere,2,1);
	MTH3D_M_vSetVectorElements(&stCenter,xS,yS,zS);
	GEO_vSetPointOfObject(p_stSphere,&stCenter,0);
	MTH3D_M_vSetVectorElements(&stCenter,xS-MTH_M_xConstFloatToReal(0.1f),yS,zS);

	GEO_vSetPointOfObject(p_stSphere,&stCenter,1);

	GEO_vCreateElementCones(p_stSphere,&hElement,1);
	GEO_vSetPointsOfIndexedCone(p_stSphere,hElement,0,1,0);
	GEO_vSetRadiusOfIndexedCone(p_stSphere,hElement,0,xRadius);
	hGameMaterial=GMT_fn_hCreateGameMaterial();
	GLI_xCreateMaterial(&hMaterial);
	GMT_fn_vSetVisualMaterial(hGameMaterial,hMaterial);

	stColor.xR=(GEO_tdxColorValue)0;
	stColor.xG=(GEO_tdxColorValue)0;
	stColor.xB=(GEO_tdxColorValue)0;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialAmbientCoef(hMaterial,&stColor);

	stColor.xR=(GEO_tdxColorValue)0;
	stColor.xG=(GEO_tdxColorValue)0;
	stColor.xB=(GEO_tdxColorValue)0;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialDiffuseCoef(hMaterial,&stColor);

	stColor.xR=(GEO_tdxColorValue)0;
	stColor.xG=(GEO_tdxColorValue)0;
	stColor.xB=(GEO_tdxColorValue)0;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialSpecularCoef(hMaterial,0,&stColor);

	stColor.xR=(GEO_tdxColorValue)0;
	stColor.xG=(GEO_tdxColorValue)0;
	stColor.xB=(GEO_tdxColorValue)0;
	stColor.xA=(GEO_tdxColorValue)0;
	GLI_xSetMaterialColor(hMaterial,&stColor);
	GLI_xSetMaterialType(hMaterial,2042);

	GEO_vSetGameMaterialOfIndexedCone(p_stSphere,hElement,0,hGameMaterial);
	GEO_vSetMaterialOfIndexedCone (p_stSphere,hElement,0,hMaterial);

	GEO_vEndModifyObject(p_stSphere);

	return p_stSphere;
}

/* 0x00416D10 */
unsigned char fn_ucGetNumberOfRLI (MS_tdxHandleToMSLight hMSLight,
                                   unsigned char *ucIndex1,
                                   unsigned char *ucIndex2,
                                   MTH_tdxReal *xPercent ) {
                                       if ( hMSLight ) {
                                           *ucIndex1 = hMSLight->ucFirstRLI ;
                                           *ucIndex2 = hMSLight->ucSecondRLI ;
                                           *xPercent = MTH_M_xDiv(MTH_M_xLongToReal(hMSLight->ucBlendPercent), MTH_M_xLongToReal(100)) ;
                                           return (hMSLight->ucNbRLIUse) ;
                                       }
                                       return (0) ;
                                   }

/* 0x00416D40 */
unsigned char fn_ucGetNumberOfRLIFromCharacter (HIE_tdxHandleToSuperObject hSprObj, unsigned char *p_ucIndex1, unsigned char *p_ucIndex2, MTH_tdxReal *p_xPercent) {
    unsigned char ucNbRLIUse=0 ;

    if ( HIE_fn_ulGetSuperObjectType(hSprObj) == HIE_C_ulActor ) {
        ucNbRLIUse = fn_ucGetNumberOfRLI (M_GetMSHandle(hSprObj, MSLight), p_ucIndex1, p_ucIndex2, p_xPercent) ;
    }
    return (ucNbRLIUse) ;

}

/* 0x00416D70 */
void __cdecl fn_vMSLightSetRLIParameter(MS_tdxHandleToMSLight hMSLight, long lNbRLI, long lIndex1, long lIndex2, long lPercent)
{
    if (hMSLight)
    {
        hMSLight->ucNbRLIUse = (unsigned char)lNbRLI;
        hMSLight->ucFirstRLI = (unsigned char)lIndex1;
        hMSLight->ucSecondRLI = (unsigned char)lIndex2;
        hMSLight->ucBlendPercent = (unsigned char)lPercent;
    }
}

/* 0x00416DB0 */
GLI_tdstLight *HIE_fn_hGetSuperObjectLight(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	if ( HIE_fn_ulGetSuperObjectType(p_SuperObjPerso) == HIE_C_ulActor )
	{
		MS_tdxHandleToMSLight hMSLight;

		hMSLight = M_GetEngineObject(p_SuperObjPerso)->h_MSLight;

		return ( hMSLight && fn_bMSLightGetLocalLight(hMSLight) ? fn_p_stMSLightGetLight(hMSLight) : NULL);
	}
	return NULL;
}
