#if !defined(__MecCamIdCard_TYPES__)
#define __MecCamIdCard_TYPES__

#include "MEC.h"
#include "MTH/MTH_flt.h"

#if !defined(ONLY_TYPES)
#define ONLY_TYPES
#define _MecCamIdCard_UNDEF
#endif

#if defined(_MecCamIdCard_UNDEF)
#undef _MecCamIdCard_UNDEF
#undef ONLY_TYPES
#endif

typedef struct DNM_stMecCameraIdCard
{

    DNM_tdeMechanicsID m_eIdentity;

	MTH_tdxReal m_xLinearSpeed;

	MTH_tdxReal m_xAngularSpeed;

	MTH_tdxReal m_xSpeedingUp;

} DNM_tdstMecCameraIdCard;

#define DNM_M_eCameraIdCardGetIdentity(_p_stCameraIdCard) ((_p_stCameraIdCard)->m_eIdentity)

#define DNM_M_xCameraIdCardGetAngularSpeed(_p_stCameraIdCard) ((_p_stCameraIdCard)->m_xAngularSpeed)
#define DNM_M_xCameraIdCardGetLinearSpeed(_p_stCameraIdCard) ((_p_stCameraIdCard)->m_xLinearSpeed)

#define DNM_M_xCameraIdCardSetAngularSpeed(_p_stCameraIdCard,xValue) ((_p_stCameraIdCard)->m_xAngularSpeed=xValue)
#define DNM_M_xCameraIdCardSetLinearSpeed(_p_stCameraIdCard,xValue) ((_p_stCameraIdCard)->m_xLinearSpeed=xValue)

#define DNM_M_xCameraIdCardGetSpeedingUp(_p_stCameraIdCard) ((_p_stCameraIdCard)->m_xSpeedingUp)
#define DNM_M_xCameraIdCardSetSpeedingUp(_p_stCameraIdCard,xValue) ((_p_stCameraIdCard)->m_xSpeedingUp = xValue)

#define DNM_M_eCameraIdCardSetIdentity(_p_stCameraIdCard,_eValue) (DNM_M_eCameraIdCardGetIdentity(_p_stCameraIdCard) = _eValue)

#define DNM_M_xCameraIdCardGetInstructionSpeed(_p_stCameraIdCard) DNM_M_Float2Real(5.)

#endif
