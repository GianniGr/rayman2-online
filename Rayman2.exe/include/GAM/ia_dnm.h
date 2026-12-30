#if !defined(__IaDnm_H__)
#define __IaDnm_H__

#pragma once

#include "SPO/HieHand.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

struct DNM_stParsingDatas;

#include "GAM/Header.h"

typedef
	struct DNM_stDynamics *(* tdpfnDynamicFunction)
	(
		struct DNM_stDynamics *_p_stDynamics,
        HIE_tdxHandleToSuperObject _hSupObj,
        struct DNM_stParsingDatas *_p_stParsingDatas,
		DNM_tdxHandleToMecIdentityCard _h_MecIdCard,
		MTH_tdxReal _xDT
	);

#define C_NumberOfMechanics 2
EXTERN tdpfnDynamicFunction g_a_pfnDynamicFunction[C_NumberOfMechanics];

void InitArrayOfDynamicFunction(struct DNM_stDynamics* (**)(struct DNM_stDynamics*,HIE_tdxHandleToSuperObject,struct DNM_stParsingDatas *,DNM_tdxHandleToMecIdentityCard,MTH_tdxReal) );

DNM_tdxHandleToMecIdentityCard  fn_h_GetCurrentDNMIdCard(HIE_tdxHandleToSuperObject p_SuperObjPerso);
void fn_vTransferSpeedInformationPLA_DNM(HIE_tdxHandleToSuperObject p_stSuperObj,short sLastFrame);

char fn_cCollideWithWallFunction(HIE_tdxHandleToSuperObject hSuperObjPerso);
char fn_cCollideWithGroundFunction(HIE_tdxHandleToSuperObject hSuperObjPerso);

void fn_vMakeCharacterReact(HIE_tdxHandleToSuperObject);
void fn_vMakeCharacterThink(HIE_tdxHandleToSuperObject);
void fn_vMakeCharacterMechanicallyReact(HIE_tdxHandleToSuperObject);
extern void fn_vAverageLinearSpeed(HIE_tdxHandleToSuperObject p_stSuperObj,unsigned char NbUsedFrames,MTH3D_tdstVector *p_result);
extern void fn_vAveragePosition(HIE_tdxHandleToSuperObject p_stSuperObj,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result);
extern void fn_vAverageSpeed(HIE_tdxHandleToSuperObject p_stSuperObj,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result);
extern void fn_vLinearApprochOnPosition(HIE_tdxHandleToSuperObject p_stSuperObj,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result);

extern void fn_vSuperObjectSetLastCollidedCharacter(HIE_tdxHandleToSuperObject hCharacter,
																HIE_tdxHandleToSuperObject _h_LastCollidedCharacter);
extern HIE_tdxHandleToSuperObject fn_hSuperObjectGetLastCollidedCharacter(HIE_tdxHandleToSuperObject hCharacter);

extern void fn_vGetScrollSpeedMatCollided(HIE_tdxHandleToSuperObject p_stSuperObj,MTH3D_tdstVector * p_stVector,unsigned long ulObstacleType);

#endif
