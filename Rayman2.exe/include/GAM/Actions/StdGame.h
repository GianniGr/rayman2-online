#include "GAM.h"

#ifndef RAYMAN2_GAM_ACTIONS_STDGAME_H
#define RAYMAN2_GAM_ACTIONS_STDGAME_H

#include "GAM/InitEnum.h"

#define	GAM_C_DesactivateAtAll		0x01
#define GAM_C_Activable				0x02
#define GAM_C_Active				0x04
#define GAM_C_AllSecondPassDone		0x08

#define GAM_C_Always				0x10
#define GAM_C_UselessCulling		0x20
#define GAM_C_AlwaysActive			0x40
#define GAM_C_TooFar				0x80

#define GAM_C_SavedMiscFlags		(GAM_C_DesactivateAtAll|GAM_C_Activable|GAM_C_Active)

struct tdstStandardGame_
{

	tdObjectType otObjectFamilyType;
	tdObjectType otObjectModelType;
	tdObjectType otObjectPersonalType;

	HIE_tdxHandleToSuperObject h_SuperObject;

	enum tdeObjectinitInit_ eInitFlagWhenOutOfZone;
	enum tdeObjectinitInit_ eInitFlagWhenDeadOrTaken;

	unsigned long ulLastTrame;

	unsigned long ubf32Capabilities;

	unsigned char ucTractionFactor;

	unsigned char ucHitPoints ;
	unsigned char ucHitPointsMax ;
	unsigned char ucHitPointsMaxMax;

	unsigned long ulCustomBits;

	unsigned char ucPlatFormType;

	unsigned char ucMiscFlags;

	unsigned char ucTransparencyZoneMin;
	unsigned char ucTransparencyZoneMax;

    unsigned long ulSaveCustomBits;

    unsigned char ucSaveHitPoints;
    unsigned char ucSaveHitPointsMax;
    unsigned char ucSaveMiscFlags;

    unsigned char ucTooFarLimit;

};

typedef struct tdstStandardGame_ * MS_tdxHandleToStandardGame;

#define GAM_C_CustBitUnseenFrozenAnimPlayer		0x00000001
#define GAM_C_CustBitNeedModuleMatrices			0x00000002
#define GAM_C_CustBitMovable					0x00000004
#define GAM_C_CustBitProjectile					0x00000008
#define GAM_C_CustBitRayHit						0x00000010
#define GAM_C_CustBitSightable					0x00000020
#define GAM_C_CustBitCannotCrushPrincipalActor	0x00000040
#define GAM_C_CustBitCollectable				0x00000080
#define GAM_C_CustBitActorHasShadow				0x00000100
#define GAM_C_CustBitShadowOnMe					0x00000200
#define GAM_C_CustBitPrunable					0x00000400
#define GAM_C_CustBitOutOfVisibility			0x00000800
#define GAM_C_CustBitUnseenFrozen				0x00001000
#define GAM_C_CustBitNoAnimPlayer				0x00002000
#define GAM_C_CustBitFightable					0x00004000
#define GAM_C_CustBitNoMechanic					0x00008000
#define GAM_C_CustBitNoAI						0x00010000
#define GAM_C_CustBitDestroyWhenAnimEnded		0x00020000
#define GAM_C_CustBitNoAnimPlayerWhenTooFar		0x00040000
#define GAM_C_CustBitNoAIWhenTooFar				0x00080000
#define GAM_C_CustBitUnfreezable				0x00100000
#define GAM_C_CustBitUsesTransparencyZone		0x00200000
#define GAM_C_CustBitNoMecaWhenTooFar			0x00400000
#define GAM_C_CustBitSoundWhenInvisible			0x00800000
#define GAM_C_CustBitProtection					0x01000000
#define GAM_C_CustBitCameraHit					0x02000000
#define GAM_C_CustBit27							0x04000000
#define GAM_C_CustBitAIUser1					0x08000000
#define GAM_C_CustBitAIUser2					0x10000000
#define GAM_C_CustBitAIUser3					0x20000000
#define GAM_C_CustBitAIUser4					0x40000000
#define GAM_C_CustBitRayman						0x80000000

#define C_ulUnchangableCustomBits				( GAM_C_CustBitOutOfVisibility | GAM_C_CustBitRayman | GAM_C_CustBitProtection )

#define C_ucPlatFormType_None                      0
#define C_ucPlatFormType_StandardPlatForm          1

extern unsigned long fn_ulStdGameSizeOf();
struct tdstEngineObject_;
extern void fn_vStdGameAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToStandardGame fn_h_StdGameRealAlloc();
extern void fn_vStdGameFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vStdGameInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vStdGameDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vStdGameCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

INLINE
tdObjectType fn_otStandardGameGetFamilyType (MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->otObjectFamilyType); }

INLINE
void fn_vStandardGameSetFamilyType (MS_tdxHandleToStandardGame h_StdGame,tdObjectType otFamilyType)
    { h_StdGame->otObjectFamilyType=otFamilyType; }

INLINE
tdObjectType fn_otStandardGameGetModelType(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->otObjectModelType); }

INLINE
void fn_vStandardGameSetModelType(MS_tdxHandleToStandardGame h_StdGame,tdObjectType otModelType)
    { h_StdGame->otObjectModelType=otModelType; }

INLINE
tdObjectType fn_otStandardGameGetPersonalType(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->otObjectPersonalType); }

INLINE
void fn_vStandardGameSetPersonalType(MS_tdxHandleToStandardGame h_StdGame,tdObjectType otPersonalType)
    { h_StdGame->otObjectPersonalType=otPersonalType; }

INLINE
unsigned long fn_ulStandardGameGetLastTrame(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->ulLastTrame); }

INLINE
void fn_vStandardGameSetLastTrame(MS_tdxHandleToStandardGame h_StdGame,unsigned long ulLastTrame)
{ h_StdGame->ulLastTrame=ulLastTrame; }

INLINE
unsigned char fn_ucStandardGameGetHitPoints(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->ucHitPoints); }

INLINE
void fn_vStandardGameSetHitPoints(MS_tdxHandleToStandardGame h_StdGame,unsigned char ucHitPoints)
    { h_StdGame->ucHitPoints=ucHitPoints; }

INLINE
unsigned char fn_ucStandardGameGetHitPointsMax(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->ucHitPointsMax); }

INLINE
void fn_vStandardGameSetHitPointsInit(MS_tdxHandleToStandardGame h_StdGame,unsigned char ucHitPointsInit)
    { h_StdGame -> ucSaveHitPoints = ucHitPointsInit ; }

INLINE
void fn_vStandardGameSetHitPointsMax(MS_tdxHandleToStandardGame h_StdGame,unsigned char ucHitPoints)
    { h_StdGame->ucHitPointsMax=ucHitPoints; }

INLINE
unsigned char fn_ucStandardGameGetHitPointsMaxMax(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->ucHitPointsMaxMax); }

INLINE
void fn_vStandardGameSetHitPointsMaxMax(MS_tdxHandleToStandardGame h_StdGame,unsigned char ucHitPoints)
    { h_StdGame->ucHitPointsMaxMax=ucHitPoints; }

INLINE
unsigned char fn_bf1StandardGameGetIsDesactivateAtAll(MS_tdxHandleToStandardGame h_StdGame)
{ return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_DesactivateAtAll ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetIsDesactivateAtAll(MS_tdxHandleToStandardGame h_StdGame,unsigned char bf1IsDesactivateAtAll)
    {
      if(bf1IsDesactivateAtAll)
		h_StdGame->ucMiscFlags |= GAM_C_DesactivateAtAll;
	  else
		h_StdGame->ucMiscFlags &= ~GAM_C_DesactivateAtAll;
    }

INLINE
unsigned char fn_bf1StandardGameGetIsActivable(MS_tdxHandleToStandardGame h_StdGame)
    { return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_Activable ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetIsActivable(MS_tdxHandleToStandardGame h_StdGame,unsigned char bf1IsActivable)
    {
      if(bf1IsActivable)
		h_StdGame->ucMiscFlags |= GAM_C_Activable;
	  else
		h_StdGame->ucMiscFlags &= ~GAM_C_Activable;
    }

INLINE
unsigned char fn_bf1StandardGameGetIsActive(MS_tdxHandleToStandardGame h_StdGame)
    { return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_Active ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetIsActive(MS_tdxHandleToStandardGame h_StdGame,unsigned char bf1IsActive)
    {
      if(bf1IsActive)
		h_StdGame->ucMiscFlags |= GAM_C_Active;
	  else
		h_StdGame->ucMiscFlags &= ~GAM_C_Active;
    }

INLINE
enum tdeObjectinitInit_ fn_eStandardGameGetInitFlagWhenOutOfZone(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->eInitFlagWhenOutOfZone); }

INLINE
void fn_vStandardGameSetInitFlagWhenOutOfZone(MS_tdxHandleToStandardGame h_StdGame,enum tdeObjectinitInit_ eInitFlagWhenOutOfZone)
    { h_StdGame->eInitFlagWhenOutOfZone=eInitFlagWhenOutOfZone; }

INLINE
enum tdeObjectinitInit_ fn_eStandardGameGetInitFlagWhenDeadOrTaken(MS_tdxHandleToStandardGame h_StdGame)
    { return(h_StdGame->eInitFlagWhenDeadOrTaken); }

INLINE
void fn_vStandardGameSetInitFlagWhenDeadOrTaken(MS_tdxHandleToStandardGame h_StdGame,enum tdeObjectinitInit_ eInitFlagWhenDeadOrTaken)
    { h_StdGame->eInitFlagWhenDeadOrTaken=eInitFlagWhenDeadOrTaken; }

INLINE
unsigned char fn_ucStandardGameGetPlatFormType(MS_tdxHandleToStandardGame h_StdGame)
    { return h_StdGame->ucPlatFormType; }

INLINE
void fn_ucStandardGameSetPlatFormType(MS_tdxHandleToStandardGame h_StdGame,unsigned char _ucPlatFormType)
    { h_StdGame->ucPlatFormType = _ucPlatFormType; }

INLINE
void fn_vStandardGameSetCapabilities(MS_tdxHandleToStandardGame h_StdGame, unsigned long _ubf32Capabilities)
    { h_StdGame->ubf32Capabilities = _ubf32Capabilities; }

INLINE
unsigned long fn_ulStandardGameGetCapabilities(MS_tdxHandleToStandardGame h_StdGame)
    { return ( h_StdGame->ubf32Capabilities ); }

INLINE
void fn_vStandardGameAddCapabilities(MS_tdxHandleToStandardGame h_StdGame, unsigned long _ubf32Capabilities)
    { h_StdGame->ubf32Capabilities |= _ubf32Capabilities; }

INLINE
void fn_vStandardGameSubCapabilities(MS_tdxHandleToStandardGame h_StdGame, unsigned long _ubf32Capabilities)
    { h_StdGame->ubf32Capabilities -= (h_StdGame->ubf32Capabilities & _ubf32Capabilities); }

INLINE
void fn_vStandardGameSetTractionFactor(MS_tdxHandleToStandardGame h_StdGame,unsigned char _ucTractionFactor)
    { h_StdGame->ucTractionFactor = _ucTractionFactor; }

INLINE
unsigned char fn_ucStandardGameGetTractionFactor(MS_tdxHandleToStandardGame h_StdGame)
    { return ( h_StdGame->ucTractionFactor ); }

INLINE
unsigned char fn_bIsAllSecondPassDone(MS_tdxHandleToStandardGame h_StdGame)
    { return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_AllSecondPassDone ? TRUE : FALSE); }

INLINE
void fn_vAllSecondPassAreDone(MS_tdxHandleToStandardGame h_StdGame)
    { h_StdGame->ucMiscFlags |= GAM_C_AllSecondPassDone; }

INLINE
unsigned long fn_ulStandardGameGetCustomBits(MS_tdxHandleToStandardGame _hStdGame)
    { return _hStdGame->ulCustomBits; }

INLINE
void fn_vStandardGameSetCustomBits(MS_tdxHandleToStandardGame _hStdGame,unsigned long _ulCustomBits)
    { _hStdGame->ulCustomBits = _ulCustomBits; }

INLINE
unsigned char fn_ucStandardGameGetTransparencyZoneMin(MS_tdxHandleToStandardGame _hStdGame)
	{ return _hStdGame->ucTransparencyZoneMin; }

INLINE
void fn_vStandardGameSetTransparencyZoneMin(MS_tdxHandleToStandardGame _hStdGame, unsigned char _ucTransparencyZoneMin)
	{ _hStdGame->ucTransparencyZoneMin = _ucTransparencyZoneMin; }

INLINE
unsigned char fn_ucStandardGameGetTransparencyZoneMax(MS_tdxHandleToStandardGame _hStdGame)
	{ return _hStdGame->ucTransparencyZoneMax; }

INLINE
void fn_vStandardGameSetTransparencyZoneMax(MS_tdxHandleToStandardGame _hStdGame, unsigned char _ucTransparencyZoneMax)
	{ _hStdGame->ucTransparencyZoneMax = _ucTransparencyZoneMax; }

extern ACP_tdxBool fn_bStandardGameIsAPlatform (HIE_tdxHandleToSuperObject hSupObj);
extern unsigned long fn_ulStandardGameGetCustomBitsSO (HIE_tdxHandleToSuperObject hSupObj);
extern void fn_vStandardGameSetCustomBitsSO(HIE_tdxHandleToSuperObject hSupObj,unsigned long ulCustomBits);

extern HIE_tdxHandleToSuperObject fn_h_StandardGameGetSuperObject(MS_tdxHandleToStandardGame h_StdGame);
extern void fn_vStandardGameSetSuperObject(MS_tdxHandleToStandardGame h_StdGame,HIE_tdxHandleToSuperObject h_SuperObject);

extern ACP_tdxBool fn_bStandardGameGetLinkToSectorFlag(MS_tdxHandleToStandardGame h_StdGame);
extern void fn_bStandardGameSetLinkToSectorFlag(MS_tdxHandleToStandardGame h_StdGame,ACP_tdxBool _bLinkValue);

extern unsigned char fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdxHandleToSuperObject hSupObj);
extern unsigned char fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdxHandleToSuperObject hSupObj);

INLINE
void fn_vStandardGameSetAlwaysActive(MS_tdxHandleToStandardGame h_StdGame,ACP_tdxBool _bAlways)
    { if(_bAlways) h_StdGame->ucMiscFlags |= GAM_C_AlwaysActive; else h_StdGame->ucMiscFlags &= ~GAM_C_AlwaysActive; }

INLINE
unsigned char fn_bStandardGameIsAlwaysActive(MS_tdxHandleToStandardGame h_StdGame)
	{ return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_AlwaysActive ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetAlways(MS_tdxHandleToStandardGame h_StdGame,ACP_tdxBool _bAlways)
    { if(_bAlways) h_StdGame->ucMiscFlags |= GAM_C_Always; else h_StdGame->ucMiscFlags &= ~GAM_C_Always; }

INLINE
unsigned char fn_bStandardGameIsAlways(MS_tdxHandleToStandardGame h_StdGame)
	{ return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_Always ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetUselessCulling(MS_tdxHandleToStandardGame h_StdGame,ACP_tdxBool _bUseless)
    { if(_bUseless) h_StdGame->ucMiscFlags |= GAM_C_UselessCulling; else h_StdGame->ucMiscFlags &= ~GAM_C_UselessCulling; }

INLINE
unsigned char fn_bStandardGameIsUselessCulling(MS_tdxHandleToStandardGame h_StdGame)
	{ return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_UselessCulling ? TRUE : FALSE); }

INLINE
void fn_vStandardGameSetTooFar(MS_tdxHandleToStandardGame h_StdGame,ACP_tdxBool _bTooFar)
    { if(_bTooFar) h_StdGame->ucMiscFlags |= GAM_C_TooFar; else h_StdGame->ucMiscFlags &= ~GAM_C_TooFar; }

INLINE
unsigned char fn_bStandardGameIsTooFar(MS_tdxHandleToStandardGame h_StdGame)
	{ return(unsigned char)(h_StdGame->ucMiscFlags & GAM_C_TooFar ? TRUE : FALSE); }

INLINE
unsigned char fn_ucStandardGameGetTooFarLimit(MS_tdxHandleToStandardGame _hStdGame)
	{ return _hStdGame->ucTooFarLimit; }

INLINE
void fn_vStandardGameSetTooFarLimit(MS_tdxHandleToStandardGame _hStdGame, unsigned char _ucTooFarLimit)
    { _hStdGame->ucTooFarLimit = _ucTooFarLimit; }

extern unsigned char fn_ucStandardGameGetTooFarLimitSO(HIE_tdxHandleToSuperObject hSupObj);

extern void fn_vStdGameInitValueSAI(MS_tdxHandleToStandardGame h_StdGame);
extern void fn_vStdGameSavedValueSAI(MS_tdxHandleToStandardGame h_StdGame);
extern void fn_vStdGameFreeInitValueSAI(MS_tdxHandleToStandardGame h_StdGame);
extern void fn_vSetHitPointsToInitValue(struct tdstEngineObject_ *_p_stObject);
extern void fn_vSetHitPointsMaxToInitValue(struct tdstEngineObject_ *_p_stObject);

extern void fn_vSetCustomBitsToInitValue(struct tdstEngineObject_ *_p_stObject);

#endif
