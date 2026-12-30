#include "acp_base.h"
#include "MEC.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "MEC/MecBase.h"
#include "MEC/MECTools.h"
#include "GMT/GmtFunct.h"

#define MEC_M_hGetMechanicsMaterial(_hGameMat) \
    GMT_fn_hGetMechanicsMaterial((GMT_tdxHandleToGameMaterial)(_hGameMat))

#include "MEC/MECDef.h"
#include "HIE/HieSpObj.h"
#include "GAM.h"

#include "GAM/Actions/StdGame.h"

#include <string.h>

#include "MEC/dnmdynam.h"
void __cdecl DNM_fn_vDynamicsInitDefault(DNM_tdstDynamics *p_stDynamic)
{

	DNM_tdstReport* p_stReport = NULL;
	unsigned long ulEndFlags = 0;

	memset ( &g_stReport, 0, sizeof(DNM_tdstMecReport) );

	p_stDynamic->m_tdstDynamicsBaseBlock.ulFlags = 0;
	p_stDynamic->m_tdstDynamicsBaseBlock.ulEndFlags &= (DNM_C_CollisionReport|DNM_C_Always|0xF);
	ulEndFlags = p_stDynamic->m_tdstDynamicsBaseBlock.ulEndFlags;

	if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
	{
		p_stReport = DNM_M_p_stDynamicsGetReport (p_stDynamic);
		DNM_p_stReportDefaultInit (p_stReport);
	}

	if (DNM_M_bDynamicsIsComplexSize(p_stDynamic)) memset ( p_stDynamic, 0, sizeof(DNM_tdstComplexDynamics) );
	else if (DNM_M_bDynamicsIsAdvancedSize(p_stDynamic)) memset ( p_stDynamic, 0, sizeof(DNM_tdstAdvancedDynamics) );
	else memset ( p_stDynamic, 0, sizeof(DNM_tdstBaseDynamics) );

	p_stDynamic->m_tdstDynamicsBaseBlock.ulEndFlags = ulEndFlags;
	if (p_stReport)
		DNM_M_DynamicsSetReport(p_stDynamic,p_stReport);

	DNM_M_vDynamicsSetInit (p_stDynamic,TRUE);

	DNM_M_vDynamicsSetNbFrame(p_stDynamic,1);

	if (DNM_M_bDynamicsIsAdvancedSize(p_stDynamic))
	{
		DNM_M_vDynamicsSetStreamFactor (p_stDynamic,MTH_C_ONE);
	}

	if (DNM_M_bDynamicsIsComplexSize(p_stDynamic))
	{
		HIE_fn_vInvalidateSuperObject (&DNM_M_hDynamicsGetPlatformSO(p_stDynamic));
	}

	memset(&g_stReport,0,sizeof(DNM_tdstMecReport));
}

/* 0x00435B70 */
void DNM_fn_vInitBaseMechanic (DNM_tdstDynamics *p_stDynamic)
{
	DNM_fn_vDynamicsInitDefault (p_stDynamic);
}

#include "MEC/mbase.h"

#include "HDL/HDL.h"

/* 0x00435B80 */
void __cdecl DNM_fn_vInitDynamic(DNM_tdstDynamics *p_stDynamic, DNM_tdxHandleToMecIdentityCard hIdCard)
{
    DNM_tdstMecBaseIdCard* p_IdCard = (DNM_tdstMecBaseIdCard*)hIdCard;

    DNM_M_vDynamicsSetAnimation(p_stDynamic,DNM_M_bBaseIdCardIsAnimation(p_IdCard));
    DNM_M_vDynamicsSetCollide(p_stDynamic,DNM_M_bBaseIdCardIsCollide(p_IdCard));
    DNM_M_vDynamicsSetGravity(p_stDynamic,DNM_M_bBaseIdCardIsGravity(p_IdCard));
    DNM_M_vDynamicsSetTilt(p_stDynamic,DNM_M_bBaseIdCardIsTilt(p_IdCard));
    DNM_M_vDynamicsSetGi(p_stDynamic,DNM_M_bBaseIdCardIsGi(p_IdCard));
    DNM_M_vDynamicsSetOnGround(p_stDynamic,DNM_M_bBaseIdCardIsOnGround(p_IdCard));
    DNM_M_vDynamicsSetClimb(p_stDynamic,DNM_M_bBaseIdCardIsClimb(p_IdCard));
    DNM_M_vDynamicsSetSpider(p_stDynamic,DNM_M_bBaseIdCardIsSpider(p_IdCard));
    DNM_M_vDynamicsSetShoot(p_stDynamic,DNM_M_bBaseIdCardIsShoot(p_IdCard));
    DNM_M_vDynamicsSetSwim(p_stDynamic,DNM_M_bBaseIdCardIsSwim(p_IdCard));
    DNM_M_vDynamicsSetCollisionControl(p_stDynamic,DNM_M_bBaseIdCardIsCollisionControl(p_IdCard));
    DNM_M_vDynamicsSetKeepWallSpeedZ(p_stDynamic,DNM_M_bBaseIdCardIsKeepWallSpeedZ(p_IdCard));
    DNM_M_vDynamicsSetSpeedLimit(p_stDynamic,DNM_M_bBaseIdCardIsSpeedLimit(p_IdCard));
    DNM_M_vDynamicsSetInertia(p_stDynamic,DNM_M_bBaseIdCardIsInertia(p_IdCard));
    DNM_M_vDynamicsSetStream(p_stDynamic,DNM_M_bBaseIdCardIsStream(p_IdCard));
    DNM_M_vDynamicsSetStickOnPlatform(p_stDynamic,DNM_M_bBaseIdCardIsStickOnPlatform(p_IdCard));
    DNM_M_vDynamicsSetScaleOption(p_stDynamic,DNM_M_bBaseIdCardIsScale(p_IdCard));
    DNM_M_vDynamicsSetGravityFactor(p_stDynamic,DNM_M_xBaseIdCardGetGravityFactor(p_IdCard));
    DNM_M_vDynamicsSetSlopeLimit(p_stDynamic,DNM_M_xBaseIdCardGetSlopeLimit(p_IdCard));
    DNM_M_bDynamicsSetMechanicChange(p_stDynamic,TRUE);
    DNM_M_vDynamicsSetNeverFall(p_stDynamic,FALSE);
    DNM_M_vDynamicsSetForceSafeWalk ( p_stDynamic, FALSE );

    MEC_fn_vComputeSlopeLimit (p_stDynamic);

    if (DNM_M_bDynamicsIsAdvancedSize(p_stDynamic))
    {
        DNM_M_vDynamicsSetSlide(p_stDynamic,DNM_M_xBaseIdCardGetSlide(p_IdCard));
        DNM_M_vDynamicsSetRebound(p_stDynamic,DNM_M_xBaseIdCardGetRebound(p_IdCard));
        DNM_M_vDynamicsSetInertiaFactorX(p_stDynamic,DNM_M_xBaseIdCardGetInertiaFactorX(p_IdCard));
        DNM_M_vDynamicsSetInertiaFactorY(p_stDynamic,DNM_M_xBaseIdCardGetInertiaFactorY(p_IdCard));
        DNM_M_vDynamicsSetInertiaFactorZ(p_stDynamic,DNM_M_xBaseIdCardGetInertiaFactorZ(p_IdCard));
        DNM_M_vDynamicsSetMaxSpeed(p_stDynamic,DNM_M_pBaseIdCardGetMaxSpeed(p_IdCard));

        MEC_fn_vRegisterCollisionTranslation (p_stDynamic,DNM_M_p_stDynamicsGetCurrentMatrix(p_stDynamic));
    }

    else if (DNM_M_bDynamicsIsComplexSize(p_stDynamic))
    {
        DNM_M_vDynamicsSetTiltIntensity(p_stDynamic,DNM_M_xBaseIdCardGetTiltIntensity(p_IdCard));
        DNM_M_vDynamicsSetTiltInertia(p_stDynamic,DNM_M_xBaseIdCardGetTiltInertia(p_IdCard));
        DNM_M_vDynamicsSetTiltOrigin(p_stDynamic,DNM_M_xBaseIdCardGetTiltOrigin(p_IdCard));
    }
}

/* 0x00435DF0 */
void DNM_fn_vChangeIdCard (DNM_tdstDynamics *_p_stDynamics,DNM_tdxHandleToMecIdentityCard _hNewIdCard)
{
    if (DNM_M_eBaseIdCardGetIdentity((DNM_tdstMecBaseIdCard*)(_hNewIdCard)) == DNM_eBase)
        DNM_fn_vInitDynamic (_p_stDynamics, _hNewIdCard);
    DNM_M_vDynamicsSetCurrentIdCard(_p_stDynamics,_hNewIdCard);
}
#define DNM_C_xCloneComplexBytes   0x338
#define DNM_C_xCloneAdvancedBytes  0x1DC
#define DNM_C_xCloneBaseBytes      0x154
#define DNM_C_xCloneReportBytes    sizeof(DNM_tdstReport)

void __cdecl DNM_fn_vDynamicsCopyClone ( DNM_tdstDynamics *_p_stDst, DNM_tdstDynamics *_p_stSrc )
{
	DNM_tdstReport* p_stReport=NULL;

	if (DNM_M_bDynamicsIsCollisionReport(_p_stDst))
	{

		p_stReport = DNM_M_p_stDynamicsGetReport (_p_stDst);
	}

	if (DNM_M_bDynamicsIsComplexSize(_p_stSrc)) memcpy ( _p_stDst, _p_stSrc, sizeof(DNM_tdstComplexDynamics) );
	else if (DNM_M_bDynamicsIsAdvancedSize(_p_stSrc)) memcpy ( _p_stDst, _p_stSrc, sizeof(DNM_tdstAdvancedDynamics) );
	else memcpy ( _p_stDst, _p_stSrc, sizeof(DNM_tdstBaseDynamics) );

	if (p_stReport)
	{
		DNM_M_DynamicsSetReport ( _p_stDst, p_stReport );
		if (DNM_M_bDynamicsIsCollisionReport(_p_stSrc))
			memcpy ( p_stReport, DNM_M_p_stDynamicsGetReport(_p_stSrc), sizeof(DNM_tdstReport) );
	}
}
