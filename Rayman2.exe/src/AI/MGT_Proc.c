#include "AI.h"
#include "AI/ProtProc.h"
#include "AI/ProtFunc.h"
#include "AI/StrIntel.h"
#include "GAM/Actions/MSMag.h"
#include "GAM.h"

#include "MGT/MGTProto.h"

/* 0x00488220 */
tdstNodeInterpret *__cdecl MGT_fn_p_stActiveMagnet(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
    enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

    MGT_fn_vAddObjectToMagnetList(hNewSuperObjPerso);
    return (p_stTree);
}
#include "AI/AI_Erm.h"

/* 0x00488260 */
tdstNodeInterpret *__cdecl MGT_fn_p_stDeactiveMagnet(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

    HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
    MS_tdxHandleToMSMagnet  hMagnet;
    enum tdeProcedureId_    eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId), p_SuperObjPerso, &hNewSuperObjPerso);

    hMagnet = M_GetMSHandle(hNewSuperObjPerso, MSMagnet);

    if (hMagnet)
    {
        if ((fn_lMSMagnetGetStatus(hMagnet) == MAGNETGROWING) || (fn_lMSMagnetGetStatus(hMagnet) == MAGNETON))
        {
            fn_vMSMagnetSetStatus(hMagnet, MAGNETRECOVERING);
        }
    }

    return (p_stTree);
}

/* 0x004882C0 */
tdstNodeInterpret *__cdecl MGT_fn_p_stSetParam(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
	MS_tdxHandleToMSMagnet		hMagnet;
	MTH_tdxReal					xValue;
	unsigned long				ulDuration;
	enum tdeProcedureId_		eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	tdstGetSetParam				stValue;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hMagnet = M_GetMSHandle(hNewSuperObjPerso,MSMagnet);

	if( hMagnet )
	{
		M_EvalNextParameter( &stValue );

		switch(eProcedureId)
		{
		case eProc_Magnet_SetStrength:
			xValue = M_GetSetParam_xValue(&stValue);
			fn_vMSMagnetSetStrength(hMagnet,xValue);
			break;
		case eProc_Magnet_SetFar:
			xValue = M_GetSetParam_xValue(&stValue);
			fn_vMSMagnetSetFar(hMagnet,xValue);
			break;
		case eProc_Magnet_SetNear:
			xValue = M_GetSetParam_xValue(&stValue);
			fn_vMSMagnetSetNear(hMagnet,xValue);
			break;
		case eProc_Magnet_SetDuration:
			ulDuration = M_GetSetParam_lValue(&stValue);
			fn_vMSMagnetSetDuration(hMagnet, ulDuration);
			break;
		default:
			M_AIFatalError(E_uwAIFatalNotValidProcedure);
		  break;
		}
	}
	return (p_stTree);
}

/* 0x004883B0 */
tdstNodeInterpret *__cdecl MGT_fn_p_stGetInfo(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
	MS_tdxHandleToMSMagnet		hMagnet;
	MTH_tdxReal					xNorm;
	unsigned long				ulDuration;
	enum tdeFuncId_				eFuncId=M_eFuncIdInterpret(p_stTree-1);
	tdstGetSetParam				stValue;

	fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId),p_SuperObjPerso,&hNewSuperObjPerso);

	hMagnet = M_GetMSHandle(hNewSuperObjPerso,MSMagnet);

	if(hMagnet==NULL) return (p_stTree);

	M_EvalNextParameter(&stValue);
	switch(eFuncId)
	{
		case eFunc_GetMagnetStrength :
			xNorm = fn_xMSMagnetGetStrength(hMagnet);
			M_Full_GetSetParam_Float(p_stValue,xNorm);
			break;
		case eFunc_GetMagnetFar:
			xNorm = fn_xMSMagnetGetFar(hMagnet);
			M_Full_GetSetParam_Float(p_stValue,xNorm);
			break;
		case eFunc_GetMagnetNear:
			xNorm = fn_xMSMagnetGetNear(hMagnet);
			M_Full_GetSetParam_Float(p_stValue,xNorm);
			break;
		case eFunc_GetMagnetDuration:
			ulDuration = fn_ulMSMagnetGetDuration(hMagnet);
			M_Full_GetSetParam_Time(p_stValue,ulDuration);
		default :
			M_AIFatalError(E_uwAIFatalNotValidFunction);
		  break;
	}

	return(p_stTree);
}

/* 0x00488480 */
tdstNodeInterpret *__cdecl fn_p_stMagnetActivated(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
    MS_tdxHandleToMSMagnet hMagnet;
    enum tdeCondId_      eCondId = M_eCondIdInterpret(p_stTree - 1);

    fn_vGetUltraOperatorPerso(
        fn_ucGetConditionUltraOperator(eCondId), p_SuperObjPerso, &hNewSuperObjPerso);

    hMagnet = M_GetMSHandle(hNewSuperObjPerso, MSMagnet);
    if (hMagnet)
    {
        switch (fn_lMSMagnetGetStatus(hMagnet))   /* 0x00415210 */
        {
        case MAGNETOFF:
        case MAGNETRECOVERING:
            *p_lValue = FALSE;
            break;
        case MAGNETON:
        case MAGNETGROWING:
            *p_lValue = TRUE;
            break;
        }
    }
    return(p_stTree);
}
