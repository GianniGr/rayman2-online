#include "GAM.h"
#include "MTH/MTH3D.h"
#include "GAM/Actions/CollSet.h"
#include "ERM/CpaError.h"
#include "SAI/SAI.h"
#include "GAM/ZdxStuff.h"
#include "GAM/Family.h"
#include "GAM/InitEnum.h"
#include "GAM/Actions/3dData.h"

#define C_ucCollSet_NO_COLLISION_WITH_MAP                  0x01
#define C_ucCollSet_NO_COLLISION_WITH_PROJECTILE           0x02
#define C_ucCollSet_NO_COLLISION_WITH_SECONDARY_CHARACTER  0x04
#define C_ucCollSet_NO_COLLISION_WITH_MAIN_CHARACTER       0x08
#define C_ucCollSet_NO_COLLISION_WITH_OTHER_SECTORS        0x20
#define C_ucCollSet_NO_COLLISION_ZDE_WITH_PROJECTILE       0x40

#define C_ucCollSet_FORCE_COLLISION_WHEN_NOT_MOVING 0x10

#define M_GAM_SOGetCollSet(hSO) M_GetMSHandle(hSO, CollSet)

#define CS_M_SAIInitFlags            0x13u

#include "GAM/ZeMem.h"

#include "GAM/ErrGame.h"
#include "GAM/Macros.h"

/* 0x00417450 */
unsigned long __cdecl fn_ulCollSetSizeOf(void)
{
 return(sizeof(struct tdstCollSet_));
}

/* 0x00417460 */
void __cdecl fn_vCollSetAlloc(struct tdstEngineObject_ *p_stObject)
{

    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_CollSet!=NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_CollSet = fn_h_CollSetRealAlloc();
    fn_vCollSetInitValueSAI(p_stObject->h_CollSet);
}

MS_tdxHandleToCollSet __cdecl fn_h_CollSetRealAlloc(void)
{
    tdstCollSet *h_CollSet;

    h_CollSet = (tdstCollSet*)M_p_GameMallocInHLM(sizeof(tdstCollSet));

    h_CollSet->ucCharacterPriority = 0;
    h_CollSet->hZddList = NULL;
    h_CollSet->hZdeList = NULL;
    h_CollSet->hZdmList = NULL;
    h_CollSet->hZdrList = NULL;
    h_CollSet->hZddActivationList = NULL;
    h_CollSet->hZdeActivationList = NULL;
    h_CollSet->hZdmActivationList = NULL;
    h_CollSet->hZdrActivationList = NULL;

    h_CollSet->stColliderInfo.ucColliderPriority = 0;

    h_CollSet->ulFBZddPriviligedZones   = 0;
    h_CollSet->ulFBZdePriviligedZones   = 0;
    h_CollSet->ulFBZdmPriviligedZones   = 0;
    h_CollSet->ulFBZdrPriviligedZones   = 0;
    h_CollSet->ucCollComputeFrequency   = 1;

    return(h_CollSet);
}

void __cdecl fn_vCollSetFree(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_CollSet == NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    fn_vCollSetFreeInitValueSAI(p_stObject->h_CollSet);  /* 0x00417de0 */
    M_GameFreeInHLM(p_stObject->h_CollSet);              /* 0x004078c0 */
}

/* 0x417db0 */
void __cdecl fn_vCollSetSavedValueSAI(MS_tdxHandleToCollSet _hCollSet)
{
}

/* 0x004175B0 */
void __cdecl fn_vCollSetInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_CollSet == NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    switch (eObjectInit) {
    case OTI_AlwaysCreated:
        break;
    case OTI_MapLoaded:
        fn_vCollSetSavedValueSAI(p_stObject->h_CollSet);   /* 0x00403290 */

    case OTI_LoadSavedGame:
    case OTI_WhenGameStart:
        fn_vCollSetInitValueSAI(p_stObject->h_CollSet);
        p_stObject->h_CollSet->stColliderInfo.ucColliderPriority = 0;
        p_stObject->h_CollSet->ulFBZddPriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdePriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdmPriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdrPriviligedZones = 0;

        fn_vCorrectAllActivationLists(p_stObject);
        break;
    case OTI_PlayerDead:
    case OTI_ReinitTheMap:
        p_stObject->h_CollSet->stColliderInfo.ucColliderPriority = 0;
        p_stObject->h_CollSet->ulFBZddPriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdePriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdmPriviligedZones = 0;
        p_stObject->h_CollSet->ulFBZdrPriviligedZones = 0;
        break;
    }
}

/* 0x004176db */
void __cdecl fn_vCollSetDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_CollSet == NULL)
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

void __cdecl fn_vCollSetCopyClone(struct tdstEngineObject_ * _p_stObjectDest,
                                      struct tdstEngineObject_ * _p_stObjectSrc)
{

    memcpy(_p_stObjectDest->h_CollSet,
           _p_stObjectSrc->h_CollSet,
           fn_ulCollSetSizeOf() - sizeof(struct stColliderInfo_));
}

unsigned char fn_ucCollSetGetColliderPriority(MS_tdxHandleToCollSet _hCollSet)
{
	return _hCollSet->stColliderInfo.ucColliderPriority;
}

/* 0x00417750 */
unsigned char fn_ucCollSetGetColliderType(MS_tdxHandleToCollSet _hCollSet)
{
	return _hCollSet->stColliderInfo.ucColliderType;
}

/* 0x00417760 */
MTH3D_tdstVector fn_stCollSetGetColliderVector(MS_tdxHandleToCollSet _hCollSet, short _wIndex)
{
	MTH3D_tdstVector stNullVect = { MTH_C_ZERO, MTH_C_ZERO, MTH_C_ZERO };

	return ( _wIndex >= 0 && _wIndex < C_wCollsetNbCollisionVectors )
	? _hCollSet->stColliderInfo.a_stColliderVectors[_wIndex]
	: stNullVect;
}

MTH_tdxReal fn_xCollSetGetColliderReal(MS_tdxHandleToCollSet _hCollSet, short _wIndex)
{
	return ( _wIndex >= 0 && _wIndex < C_wCollsetNbCollisionReals )
	? _hCollSet->stColliderInfo.a_xColliderReals[_wIndex]
	: MTH_C_ZERO;
}

void __cdecl fn_vCollSetSetColliderPriority(MS_tdxHandleToCollSet _hCollSet, unsigned char _ucPri)
{
    _hCollSet->stColliderInfo.ucColliderPriority = _ucPri;
}

void __cdecl fn_vCollSetSetColliderType(MS_tdxHandleToCollSet _hCollSet, unsigned char _ucType)
{
    _hCollSet->stColliderInfo.ucColliderType = _ucType;
}

void __cdecl fn_vCollSetSetColliderVector(MS_tdxHandleToCollSet _hCollSet, short _wIndex,
                                              MTH3D_tdstVector *_p_stVector)
{
    if (_wIndex >= 0 && _wIndex < C_wCollsetNbCollisionVectors)
        _hCollSet->stColliderInfo.a_stColliderVectors[_wIndex] = *_p_stVector;
}

void __cdecl fn_vCollSetSetColliderReal(MS_tdxHandleToCollSet _hCollSet, short _wIndex, MTH_tdxReal _xReal)
{
    if (_wIndex >= 0 && _wIndex < C_wCollsetNbCollisionReals)
        _hCollSet->stColliderInfo.a_xColliderReals[_wIndex] = _xReal;
}

/* 0x417870 */
ZDX_tdxHandleToZdxList __cdecl CS_fn_hGetZdxList(unsigned char ucZoneType, HIE_tdxHandleToSuperObject hSuperObj)
{
   if( !M_GetMSHandle(hSuperObj,CollSet) )
      return NULL;
   switch(ucZoneType)
   {
   case C_ucTypeZdd:
      return( CS_M_GetZdxList(Zdd,M_GetMSHandle(hSuperObj,CollSet)) );
      break;
   case C_ucTypeZde:
      return( CS_M_GetZdxList(Zde,M_GetMSHandle(hSuperObj,CollSet)) );
      break;
   case C_ucTypeZdm:
      return( CS_M_GetZdxList(Zdm,M_GetMSHandle(hSuperObj,CollSet)) );
      break;
   case C_ucTypeZdr:
      return( CS_M_GetZdxList(Zdr,M_GetMSHandle(hSuperObj,CollSet)) );
      break;
   default:
      return NULL;
      break;
   }
}

ZDX_tdxHandleToCsaList __cdecl CS_fn_hGetActivationList(unsigned char ucZoneType, HIE_tdxHandleToSuperObject hSuperObj)
{
    MS_tdxHandleToCollSet h_CollSet = hSuperObj ? M_GetMSHandle(hSuperObj,CollSet) : NULL;

    return( h_CollSet ? CS_fn_hGetActivationListInCollSet(ucZoneType,h_CollSet) : NULL);
}

ZDX_tdxHandleToCsaList __cdecl CS_fn_hGetActivationListInCollSet(unsigned char ucZoneType, MS_tdxHandleToCollSet hCollSet)
{
   switch(ucZoneType)
   {
   case C_ucTypeZdd:
      return( CS_M_GetActivationList(Zdd,hCollSet) );
      break;
   case C_ucTypeZde:
      return( CS_M_GetActivationList(Zde,hCollSet) );
      break;
   case C_ucTypeZdm:
      return( CS_M_GetActivationList(Zdm,hCollSet) );
      break;
   case C_ucTypeZdr:
      return( CS_M_GetActivationList(Zdr,hCollSet) );
      break;
   default:
      return NULL;
      break;
   }
}

unsigned char CS_fn_ucGetCharacterPriority(MS_tdxHandleToCollSet _hCollSet)
{
   return( _hCollSet->ucCharacterPriority );
}

void CS_fn_vSetCharacterPriority(MS_tdxHandleToCollSet hCollSet,unsigned char _ucPriority)
{
   hCollSet->ucCharacterPriority = _ucPriority;
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithMap (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_WITH_MAP);
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithProjectile (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_WITH_PROJECTILE);
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_WITH_SECONDARY_CHARACTER);
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithMainCharacter (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_WITH_MAIN_CHARACTER);
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionWithOtherSectors (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_WITH_OTHER_SECTORS);
}

ACP_tdxBool fn_bCollSetGetCharacterNoCollisionZdeWithProjectile (MS_tdxHandleToCollSet _hCollSet)
{
    return (ACP_tdxBool) (_hCollSet->ucCollisionFlag & C_ucCollSet_NO_COLLISION_ZDE_WITH_PROJECTILE);
}

void fn_vCollSetSetCharacterNoCollisionWithMap (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_WITH_MAP;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_WITH_MAP;
}

void fn_vCollSetSetCharacterNoCollisionWithProjectile (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_WITH_PROJECTILE;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_WITH_PROJECTILE;
}

void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_WITH_SECONDARY_CHARACTER;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_WITH_SECONDARY_CHARACTER;
}

void fn_vCollSetSetCharacterNoCollisionWithMainCharacter (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_WITH_MAIN_CHARACTER;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_WITH_MAIN_CHARACTER;
}

void fn_vCollSetSetCharacterNoCollisionWithOtherSectors (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_WITH_OTHER_SECTORS;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_WITH_OTHER_SECTORS;
}

void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile (MS_tdxHandleToCollSet _hCollSet, ACP_tdxBool _bValue)
{
    if (_bValue)  _hCollSet->ucCollisionFlag |=   C_ucCollSet_NO_COLLISION_ZDE_WITH_PROJECTILE;
            else  _hCollSet->ucCollisionFlag &= ~ C_ucCollSet_NO_COLLISION_ZDE_WITH_PROJECTILE;
}

ACP_tdxBool fn_bGetCharacterForceCollisionWhenNotMoving (HIE_tdxHandleToSuperObject _hSuperObject)
{
    MS_tdxHandleToCollSet h_CollSet = _hSuperObject ? M_GetMSHandle(_hSuperObject,CollSet) : NULL;

    return (ACP_tdxBool) (h_CollSet ? h_CollSet -> ucCollisionFlag & C_ucCollSet_FORCE_COLLISION_WHEN_NOT_MOVING : FALSE);
}

void fn_vCollSetSetCollComputeFrequency(MS_tdxHandleToCollSet _hCollSet,unsigned char _ucFrequency)
{
    _hCollSet -> ucCollComputeFrequency = _ucFrequency;
}

unsigned char fn_ucCollSetGetCollComputeFrequency(MS_tdxHandleToCollSet _hCollSet)
{
    return (unsigned char)(_hCollSet ? _hCollSet -> ucCollComputeFrequency : 1);
}

unsigned char fn_ucCollSetGetCollComputeFrequencySO(HIE_tdxHandleToSuperObject hSuperObj)
{
    MS_tdxHandleToCollSet h_CollSet = hSuperObj ? M_GetMSHandle(hSuperObj,CollSet) : NULL;

    return (unsigned char)( h_CollSet ? fn_ucCollSetGetCollComputeFrequency( h_CollSet ) : 1 );
}

void __cdecl fn_vCorrectAllActivationLists(struct tdstEngineObject_ *_p_stObject)
{
   if( _p_stObject->h_CollSet )
   {
      long lNumberOfState;
      MS_tdxHandleToCollSet hCollSet;
      tdstFamily *  hFamily;

      hCollSet = _p_stObject->h_CollSet;
      hFamily = (tdstFamily *)fn_h3dDataGetFamily(_p_stObject->h_3dData);
      lNumberOfState = LST2_M_StaticGetNumberOfElements(&hFamily->hForStateArray);
      if( hCollSet->hZddActivationList )
         fn_vCorrectActivationList(hCollSet->hZddActivationList,lNumberOfState);
      if( hCollSet->hZdeActivationList )
         fn_vCorrectActivationList(hCollSet->hZdeActivationList,lNumberOfState);
      if( hCollSet->hZdmActivationList )
         fn_vCorrectActivationList(hCollSet->hZdmActivationList,lNumberOfState);
      if( hCollSet->hZdrActivationList )
         fn_vCorrectActivationList(hCollSet->hZdrActivationList,lNumberOfState);
   }
}

void __cdecl fn_vSetCurrentZoneSetOfType(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet,
                                             ZDX_tdxHandleToZoneSetList _hCurrentZoneSet)
{
   switch( _ucZoneType )
   {
   case C_ucTypeZdd:
      _hCollSet->hZddCurrentActivation = _hCurrentZoneSet;
      break;
   case C_ucTypeZdr:
      _hCollSet->hZdrCurrentActivation = _hCurrentZoneSet;
      break;
   case C_ucTypeZde:
      _hCollSet->hZdeCurrentActivation = _hCurrentZoneSet;
      break;
   case C_ucTypeZdm:
      _hCollSet->hZdmCurrentActivation = _hCurrentZoneSet;
      break;
   }
}

ZDX_tdxHandleToZoneSetList __cdecl fn_hGetCurrentZoneSetOfType(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet)
{
   switch( _ucZoneType )
   {
   case C_ucTypeZdd:
      return( _hCollSet->hZddCurrentActivation );
      break;
   case C_ucTypeZdr:
      return( _hCollSet->hZdrCurrentActivation );
      break;
   case C_ucTypeZde:
      return( _hCollSet->hZdeCurrentActivation );
      break;
   case C_ucTypeZdm:
      return( _hCollSet->hZdmCurrentActivation );
      break;
   }
   return (ZDX_tdxHandleToZoneSetList)(uintptr_t)_ucZoneType;
}

unsigned long __cdecl CS_fn_ulGetPrivilegedActivationZoneInCollSet(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet)
{
   switch( _ucZoneType )
   {
   case C_ucTypeZdd:
      return CS_M_GetPrivilegedZone(Zdd,_hCollSet);
      break;
   case C_ucTypeZdr:
      return CS_M_GetPrivilegedZone(Zdr,_hCollSet);
      break;
   case C_ucTypeZde:
      return CS_M_GetPrivilegedZone(Zde,_hCollSet);
      break;
   case C_ucTypeZdm:
      return CS_M_GetPrivilegedZone(Zdm,_hCollSet);
      break;
   }
   return _ucZoneType;
}

void __cdecl CS_fn_vSetPrivilegedActivationZoneInCollSet(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet,
                                                         unsigned long _ulFB)
{
   switch( _ucZoneType )
   {
   case C_ucTypeZdd:
      CS_M_SetPrivilegedZone(Zdd,_hCollSet,_ulFB);
      break;
   case C_ucTypeZdr:
      CS_M_SetPrivilegedZone(Zdr,_hCollSet,_ulFB);
      break;
   case C_ucTypeZde:
      CS_M_SetPrivilegedZone(Zde,_hCollSet,_ulFB);
      break;
   case C_ucTypeZdm:
      CS_M_SetPrivilegedZone(Zdm,_hCollSet,_ulFB);
      break;
   }
}

void __cdecl CS_fn_vSetPrivilegedActivationZone(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet,
                                                short _wIndex, tdeCollSetPrivilegedActivation _ePrivilege)
{
	unsigned long ulFB;
	short		  wDecal;

	wDecal = (short)(_wIndex<<1);
	ulFB   = CS_fn_ulGetPrivilegedActivationZoneInCollSet(_ucZoneType,_hCollSet);
	switch(_ePrivilege)
	{
	case edmPriviligedDefault:
		ulFB &= ~((long)(3 << wDecal));
		break;
	case edmPriviligedActivated:
		ulFB &= ~((long)(3 << wDecal));
		ulFB |= (1 << wDecal);
		break;
	case edmPriviligedDisactivated:
		ulFB &= ~((long)(3 << wDecal));
		ulFB |= (2 << wDecal);
		break;
	default:
   break;
	}
	CS_fn_vSetPrivilegedActivationZoneInCollSet(_ucZoneType,_hCollSet,ulFB);
}

tdeCollSetPrivilegedActivation __cdecl CS_fn_eGetPrivilegedActivationZone(unsigned char _ucZoneType, MS_tdxHandleToCollSet _hCollSet,
                                                         short _wIndex)
{
    unsigned long ulFB;
    unsigned char ucFlags;
    short		  wDecal;

    ulFB    = CS_fn_ulGetPrivilegedActivationZoneInCollSet(_ucZoneType,_hCollSet);
    if(!ulFB)
        return edmPriviligedDefault;
    wDecal  = (short)(_wIndex << 1);
    ulFB   &= (3 << wDecal);
    ucFlags	= (unsigned char)(ulFB >> wDecal);

    switch(ucFlags)
    {
    case 0:
        return edmPriviligedDefault;
        break;
    case 1:
        return edmPriviligedActivated;
        break;
    case 2: return edmPriviligedDisactivated;
    break;
}
return edmNumberOfPrivilegedActivation;
}

void __cdecl fn_vCollSetInitValueSAI(MS_tdxHandleToCollSet _hCollSet)
{

    SAI_fn_bInsertCharInTable((void*)&_hCollSet->ucCollisionFlag,		CS_M_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void*)&_hCollSet->ucCollComputeFrequency,CS_M_SAIInitFlags);
}

void __cdecl fn_vCollSetFreeInitValueSAI(MS_tdxHandleToCollSet _hCollSet)
{

    SAI_fn_bRemoveValueFromTable((void*)&_hCollSet->ucCollisionFlag,		CS_M_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void*)&_hCollSet->ucCollComputeFrequency,	CS_M_SAIInitFlags);
}
