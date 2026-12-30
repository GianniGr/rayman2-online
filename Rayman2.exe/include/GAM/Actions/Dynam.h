#if !defined(__Dynam_H__)
#define __Dynam_H__

#pragma once

#include "GAM/Header.h"

#include "acp_base.h"
#include "GAM/InitEnum.h"
struct tdstEngineObject_;   /* file scope: the prototypes below name it */
#include "SPO/HieHand.h"

#undef EXTERN
#define EXTERN extern

#include "MEC/dnmmecid.h"

#define C_ulMecEngDesc_DEFAULT    0x00000000
#define C_ulMecEngDesc_PATHKNOWN  0x00000001
#define C_ulMecEngDesc_DISTANTOBJ 0x00010000

struct tdstDynam_
{

	struct DNM_stDynamics *p_stDynamics;

	struct DNM_stParsingDatas *p_stParsingDatas;

	DNM_tdeMechanicsID eUsedMechanics;
};

typedef enum eDynamicSize_
{
	eDynamicSizeBase,
	eDynamicSizeAdvanced,
	eDynamicSizeComplex
} eDynamicSize;

typedef struct tdstDynam_ * MS_tdxHandleToDynam;

#define C_SectionDynamDescription               "Dynam"

#define C_EntryDynamType						"DynamicsType"
#define C_szSlideFactorX						"SlideFactorX"
#define C_szSlideFactorY						"SlideFactorY"
#define C_szSlideFactorZ						"SlideFactorZ"

#define C_szDynamicSizeBase						"Base"
#define C_szDynamicSizeAdvanced					"Advanced"
#define C_szDynamicSizeComplex					"Complex"

extern void fn_vUpdateDynamicsMS(struct tdstEngineObject_ *p_stObject);

extern unsigned long fn_ulDynamSizeOf();
extern void fn_vDynamAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToDynam fn_h_DynamRealAlloc();                          /* 0x00412C70 */
extern void fn_vDynamFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vDynamInit(struct tdstEngineObject_ *p_stObject,tdeObjectTreeInit eObjectInit);
extern void fn_vDynamDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vDynamCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

extern void fn_v_DynamicAlloc ( MS_tdxHandleToDynam h_Dynam, eDynamicSize eSize, ACP_tdxBool bCollision, ACP_tdxBool bAlways );
extern void fn_v_DynamicFree  ( MS_tdxHandleToDynam h_Dynam );

extern struct DNM_stDynamics *fn_p_stDynamGetDynamics(MS_tdxHandleToDynam h_Dynam);            /* 0x00419B90 */
extern struct DNM_stParsingDatas *fn_p_stDynamGetParsingDatas(MS_tdxHandleToDynam h_Dynam);       /* 0x0042DE30 */
extern DNM_tdeMechanicsID fn_eDynamGetUsedMechanics(MS_tdxHandleToDynam h_Dynam);

extern ACP_tdxBool fn_b_DynamGetIfCanHangSmthgOn(MS_tdxHandleToDynam h_Dynam);
extern ACP_tdxBool fn_b_DynamGetIfIsAMobile(MS_tdxHandleToDynam h_Dynam);
extern unsigned char fn_uc_DynamGetObjectType(MS_tdxHandleToDynam h_Dynam);
extern unsigned long fn_ulDynamGetMecEngDesc(MS_tdxHandleToDynam h_Dynam);

extern void fn_vDynamSetDynamics(MS_tdxHandleToDynam h_Dynam,struct DNM_stDynamics *p_stDynam);     /* 0x0042DB20 */
extern void fn_vDynamSetParsingDatas(MS_tdxHandleToDynam h_Dynam,struct DNM_stParsingDatas *p_stParsingDatas);
extern void fn_vDynamSetUsedMechanics(MS_tdxHandleToDynam h_Dynam,DNM_tdeMechanicsID eUsedMechanics);

extern void fn_vDynamSetDefaultMecEngDesc(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetPathKnown(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetPathUnknown(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetDistantObject(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetNearObject(MS_tdxHandleToDynam h_Dynam);
extern ACP_tdxBool fn_bDynamIsPathKnown(MS_tdxHandleToDynam h_Dynam);
extern ACP_tdxBool fn_bDynamIsObjectDistant(MS_tdxHandleToDynam h_Dynam);

extern ACP_tdxBool fn_bDynamTakeCareOfEnvironment(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetStableEnvironment(MS_tdxHandleToDynam h_Dynam);
extern void fn_vDynamSetDynamicsEnvironment(MS_tdxHandleToDynam h_Dynam);

extern void fn_vInitDynamicalFunctionPointer(struct tdstDynam_ *p_stDynam);
extern void fn_v_DynamUpdateDNMObjectTypeFromMS(struct tdstDynam_ *p_stDynam);

extern struct DNM_stDynamics* fn_p_stDynamGetDynamicsSO (HIE_tdxHandleToSuperObject hSupObj);   /* 0x00413110 */
ACP_tdxBool fn_bSetPositionWithoutCollideTest(HIE_tdxHandleToSuperObject p_SuperObjPerso, struct MTH3D_tdstVector_ *p_stVertex);

#endif
