#ifndef GAM_ACTIONS_COLLSET_H
#define GAM_ACTIONS_COLLSET_H

#include "acp_base.h"
#include "MTH/MTH3D.h"
#include "SPO/HieHand.h"
#include "GAM/InitEnum.h"
#include "GAM/Macros.h"
struct tdstEngineObject_;

#define C_wCollsetNbCollisionVectors 2
#define C_wCollsetNbCollisionReals	2

#include "GAM/GAMHandl.h"

typedef struct tdstCollSet_
{
   ZDX_tdxHandleToZdxList hZddList;
   ZDX_tdxHandleToZdxList hZdeList;
   ZDX_tdxHandleToZdxList hZdmList;
   ZDX_tdxHandleToZdxList hZdrList;
   ZDX_tdxHandleToCsaList hZddActivationList;
   ZDX_tdxHandleToCsaList hZdeActivationList;
   ZDX_tdxHandleToCsaList hZdmActivationList;
   ZDX_tdxHandleToCsaList hZdrActivationList;

   ZDX_tdxHandleToZoneSetList hZddCurrentActivation;
   ZDX_tdxHandleToZoneSetList hZdeCurrentActivation;
   ZDX_tdxHandleToZoneSetList hZdrCurrentActivation;
   ZDX_tdxHandleToZoneSetList hZdmCurrentActivation;

	unsigned long ulFBZddPriviligedZones;
	unsigned long ulFBZdePriviligedZones;
	unsigned long ulFBZdmPriviligedZones;
	unsigned long ulFBZdrPriviligedZones;
    unsigned char ucCollComputeFrequency;

    unsigned char ucCharacterPriority;
    unsigned char ucCollisionFlag;

	struct stColliderInfo_
	{
		MTH3D_tdstVector	a_stColliderVectors[C_wCollsetNbCollisionVectors];
		MTH_tdxReal			a_xColliderReals[C_wCollsetNbCollisionReals];
		unsigned char		ucColliderType;

		unsigned char		ucColliderPriority;
		unsigned char		a2_ucUnused[2];
	} stColliderInfo;

} tdstCollSet;

M_BeginDeclareEnumerate(tdeCollSetPrivilegedActivation)
 edmPriviligedDefault		= 0x00,
 edmPriviligedActivated		= 0x01,
 edmPriviligedDisactivated	= 0x02,
 edmNumberOfPrivilegedActivation
M_EndDeclareEnumerate(tdeCollSetPrivilegedActivation,unsigned char)

typedef struct tdstCollSet_ * MS_tdxHandleToCollSet;

#define CS_M_GetZdxList(ZoneType,p_stCollSet)								((p_stCollSet)->h##ZoneType##List)
#define CS_M_GetActivationList(ZoneType,p_stCollSet)						((p_stCollSet)->h##ZoneType##ActivationList)
#define CS_M_GetPrivilegedZone(ZoneType,p_stCollSet)						((p_stCollSet)->ulFB##ZoneType##PriviligedZones)
#define CS_M_SetPrivilegedZone(ZoneType,p_stCollSet,ulValue)				((p_stCollSet)->ulFB##ZoneType##PriviligedZones=ulValue)

extern unsigned char fn_ucCollSetGetColliderPriority(MS_tdxHandleToCollSet _hCollSet);
extern unsigned char fn_ucCollSetGetColliderPrioritySO (HIE_tdxHandleToSuperObject _hSuperObject);
extern unsigned char fn_ucCollSetGetColliderType(MS_tdxHandleToCollSet _hCollSet);
extern MTH3D_tdstVector fn_stCollSetGetColliderVector(MS_tdxHandleToCollSet _hCollSet, short _wIndex);
extern MTH_tdxReal fn_xCollSetGetColliderReal(MS_tdxHandleToCollSet _hCollSet, short _wIndex);
extern void fn_vCollSetSetColliderPriority(MS_tdxHandleToCollSet _hCollSet, unsigned char _ucPri);
extern void fn_vCollSetSetColliderType(MS_tdxHandleToCollSet _hCollSet, unsigned char _ucType);
extern void fn_vCollSetSetColliderVector(MS_tdxHandleToCollSet _hCollSet, short _wIndex, MTH3D_tdstVector *_p_stVector);
extern void fn_vCollSetSetColliderReal(MS_tdxHandleToCollSet _hCollSet, short _wIndex, MTH_tdxReal _xReal);

extern ZDX_tdxHandleToZdxList CS_fn_hGetZdxList(unsigned char ucZoneType,HIE_tdxHandleToSuperObject hSuperObj);
extern ZDX_tdxHandleToCsaList CS_fn_hGetActivationList(unsigned char ucZoneType,HIE_tdxHandleToSuperObject hSuperObj);
extern ZDX_tdxHandleToCsaList CS_fn_hGetActivationListInCollSet(unsigned char ucZoneType,MS_tdxHandleToCollSet hCollSet);

extern unsigned char CS_fn_ucGetCharacterPriority(MS_tdxHandleToCollSet _hCollSet);
extern void CS_fn_vSetCharacterPriority(MS_tdxHandleToCollSet hCollSet,unsigned char _ucPriority);

void                fn_vCorrectAllActivationLists(struct tdstEngineObject_ *p_stObject);

extern unsigned long fn_ulCollSetSizeOf();
extern void fn_vCollSetAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToCollSet fn_h_CollSetRealAlloc();
extern void fn_vCollSetFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vCollSetInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vCollSetDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vCollSetCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

extern unsigned char fn_ucCollSetGetCharacterCollisionFlag(MS_tdxHandleToCollSet _hCollSet);
extern void fn_vCollSetSetCharacterCollisionFlag(MS_tdxHandleToCollSet _hCollSet,unsigned char _ucCollisionFlag);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithMap                (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithProjectile         (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithMainCharacter      (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterForceCollisionWhenNotMoving       (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithOtherSectors       (MS_tdxHandleToCollSet _hCollSet);
extern ACP_tdxBool fn_bCollSetGetCharacterNoCollisionZdeWithProjectile      (MS_tdxHandleToCollSet _hCollset);
extern void        fn_vCollSetSetCharacterNoCollisionWithMap                (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterNoCollisionWithProjectile         (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterNoCollisionWithMainCharacter      (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterForceCollisionWhenNotMoving       (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterNoCollisionWithOtherSectors       (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);
extern void        fn_vCollSetSetCharacterNoCollisionZdeWithProjectile      (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue);

extern ACP_tdxBool fn_bGetCharacterNoCollisionWithMap                       (HIE_tdxHandleToSuperObject _hSuperObject);
extern ACP_tdxBool fn_bGetCharacterForceCollisionWhenNotMoving              (HIE_tdxHandleToSuperObject _hSuperObject);
extern void        fn_vSetCharacterNoCollisionWithMap                       (HIE_tdxHandleToSuperObject _hSuperObject, ACP_tdxBool _bValue);

extern void fn_vCollSetSetCollComputeFrequency(MS_tdxHandleToCollSet _hCollSet,unsigned char _ucFrequency);
extern unsigned char fn_ucCollSetGetCollComputeFrequency(MS_tdxHandleToCollSet _hCollSet);
extern unsigned char fn_ucCollSetGetCollComputeFrequencySO(HIE_tdxHandleToSuperObject hSuperObj);

void fn_vSetCurrentZoneSetOfType(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet,ZDX_tdxHandleToZoneSetList _hCurrentZoneSet);
ZDX_tdxHandleToZoneSetList fn_hGetCurrentZoneSetOfType(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet);

extern unsigned long CS_fn_ulGetPrivilegedActivationZoneInCollSet(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet);
extern void			CS_fn_vSetPrivilegedActivationZoneInCollSet(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet, unsigned long _ulFB);
extern void			CS_fn_vSetPrivilegedActivationZone(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet,short _wIndex, tdeCollSetPrivilegedActivation _ePrivilege);
extern tdeCollSetPrivilegedActivation CS_fn_eGetPrivilegedActivationZone(unsigned char _ucZoneType,MS_tdxHandleToCollSet _hCollSet,short _wIndex);

extern void fn_vCollSetInitValueSAI(MS_tdxHandleToCollSet _hCollSet);
extern void fn_vCollSetFreeInitValueSAI(MS_tdxHandleToCollSet _hCollSet);

#endif
