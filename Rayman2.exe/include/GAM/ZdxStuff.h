#ifndef GAM_ZDXSTUFF_MIRROR_H
#define GAM_ZDXSTUFF_MIRROR_H

#include "LST/LstDef2.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

#include "GAM/GAMHandl.h"
struct HIE_tdstSuperObject_;   /* file scope: the prototypes below name it */

typedef struct tdstGeometricZdxList_ *       ZDX_tdxHandleToGeoZdxList;
typedef struct tdstZdxIndexList_ *           ZDX_tdxHandleToZdxIndexList;
typedef struct tdstZoneSetEncapsulation_ *   ZDX_tdxHandleToZoneSetEncapsulation;

LST2_M_StaticUseListOf(ZDX_tdxHandleToGeoZdxList);
LST2_M_StaticUseListOf(ZDX_tdxHandleToZoneSetList);
LST2_M_StaticUseListOf(ZDX_tdxHandleToZdxIndexList);
LST2_M_StaticUseListOf(ZDX_tdxHandleToZoneSetEncapsulation);

#ifdef D_ZdxStuff_StructureDefine
typedef struct tdstCsaList_
{
   LST2_M_StaticAnchorDeclaration(ZDX_tdxHandleToZoneSetEncapsulation) hZoneSetEncapsulationList;

} tdstCsaList;

typedef struct tdstZdxList_
{
   LST2_M_StaticAnchorDeclaration(ZDX_tdxHandleToGeoZdxList) hGeoZdxList;
   unsigned short uwNumberOfZdx;

} tdstZdxList;

typedef struct tdstGeometricZdxList_
{
   LST2_M_StaticElementDeclaration(ZDX_tdxHandleToGeoZdxList)
   ACP_tdxHandleOfObject hGeoObj;

} tdstGeometricZdxList;

typedef struct tdstZoneSetList_
{
   LST2_M_StaticAnchorDeclaration(ZDX_tdxHandleToZdxIndexList) hZdxIndexList;

} tdstZoneSetList;

typedef struct tdstZdxIndexList_
{
   LST2_M_StaticElementDeclaration(ZDX_tdxHandleToZdxIndexList)
   unsigned short uwZdxIndex;

} tdstZdxIndexList;

typedef struct tdstZoneSetEncapsulation_
{
   LST2_M_StaticElementDeclaration(ZDX_tdxHandleToZoneSetEncapsulation)
   tdstZoneSetList * p_stZoneSetList;
   unsigned short uwIndex;
} tdstZoneSetEncapsulation;
#endif

#define C_ucTypeZdd                          (unsigned char)0
#define C_ucTypeZdm                          (unsigned char)1
#define C_ucTypeZde                          (unsigned char)2
#define C_ucTypeZdr                          (unsigned char)3

#include "SPO/HieHand.h"
long fn_lGetZdxListNumberOfElements(unsigned char ucZoneType,HIE_tdxHandleToSuperObject hSuperObj);

unsigned short fn_uwGetIndexFromZdxIndexList(struct tdstZdxIndexList_ * p_stZdxIndexList);

extern ZDX_tdxHandleToZoneSetList fn_p_stGetCurrentZoneSetOfType2(unsigned char ucZoneType,HIE_tdxHandleToSuperObject hSuperObj);

extern ACP_tdxHandleOfObject fn_hGetGeometricZdxOfTypeAtIndex(unsigned char ucZoneType,unsigned short uwIndex,HIE_tdxHandleToSuperObject hSuperObj);

struct HIE_tdstSuperObject_;
void fn_vGetAllCharactersInContactWithThisZde(HIE_tdxHandleToSuperObject _hSuperObj,unsigned char _ucModuleOrCharacter,unsigned char _ucChannelNumber,HIE_tdxHandleToSuperObject * _hSuperObjTable,unsigned short * _p_wNumber,GMT_tdxMask _wMaterialMask);

GMT_tdxHandleToGameMaterial fn_hIsTypeExistsInGeoObj(ACP_tdxHandleOfObject _hGeoObj,GMT_tdxMask _wMaterialMask);

ACP_tdxBool fn_bThisZdeFromOneVsAllZdeFromTwo(
            HIE_tdxHandleToSuperObject _hCharacterONE,
            unsigned char _ucModuleOrCharacter,
            unsigned char _ucChannelNumber,
            HIE_tdxHandleToSuperObject _hCharacterTWO,
            GMT_tdxMask _wMaterialMask);

ACP_tdxBool fn_bThisZdeFromOneVsThisZdeFromTwo(
            HIE_tdxHandleToSuperObject _hCharacterONE,
            unsigned char _ucModuleOrCharacterForONE,
            unsigned char _ucChannelNumberForONE,
            HIE_tdxHandleToSuperObject _hCharacterTWO,
            unsigned char _ucModuleOrCharacterForTWO,
            unsigned char _ucChannelNumberForTWO);

ACP_tdxBool fn_bThisTypeFromOneVsThisTypeFromTwo(
            HIE_tdxHandleToSuperObject _hCharacterONE,
            GMT_tdxMask _wMaterialMaskOfONE,
            HIE_tdxHandleToSuperObject _hCharacterTWO,
            GMT_tdxMask _wMaterialMaskOfTWO);

void fn_vThisTypeVsThisType(
            HIE_tdxHandleToSuperObject _hCharacter,
            GMT_tdxMask _wCharacterMask,
            GMT_tdxMask _wOthersMask,
            HIE_tdxHandleToSuperObject * _p_hObjectTable,
            unsigned short * _p_uwNumber);

/* 0x0040D7A0 */
ACP_tdxBool fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(
            HIE_tdxHandleToSuperObject _hCharacterONE,
            unsigned char _ucModuleOrCharacter,
            unsigned char _ucChannelNumber,
            HIE_tdxHandleToSuperObject _hCharacterTWO);
ACP_tdxBool fn_bIsCharacterTWODetectedByCharacterOne(
            HIE_tdxHandleToSuperObject _hCharacterONE,
            HIE_tdxHandleToSuperObject _hCharacterTWO);

void                fn_vFirstTimeInitCollisionGeometricObject(void); /* 0x0040dd40 */

/* 0x0040DBB0 */
ACP_tdxHandleOfObject fn_hStaticMakeOneObjectFromManyZdx(
            unsigned char _ucZoneType,
            HIE_tdxHandleToSuperObject _hCharacter);

/* 0x0040DB90 */
ACP_tdxHandleOfObject fn_hMakeOneObjectFromManyZdx(
            unsigned char _ucZoneType,
            HIE_tdxHandleToSuperObject _hCharacter);

/* 0x0040DBD0 */
ACP_tdxHandleOfObject fn_hMakeOneObjectFromManyOthers(
            unsigned char _ucZoneType,
            HIE_tdxHandleToSuperObject _hCharacter,
			ACP_tdxHandleOfObject _hTargetObject);

/* 0x0040DE70 */
unsigned char fn_eGetPrivilegedActivationZoneOfCharacter(
	unsigned char _ucZoneType,
    HIE_tdxHandleToSuperObject _hCharacter,
    ACP_tdxIndex _xIndex);

ACP_tdxBool fn_bIsAllDefaultPrivilegedActivationZoneOfCharacter(
	unsigned char _ucZoneType,
    HIE_tdxHandleToSuperObject _hCharacter);

/* 0x0040C9F0 */
void fn_vUpdateCurrentActivationForCharacter(HIE_tdxHandleToSuperObject _hCharacter);

ACP_tdxHandleOfObject fn_hIsThisZoneActive(
   HIE_tdxHandleToSuperObject _hCharacter,
   unsigned char _ucZoneType,
   unsigned char _ucZoneNumber);

/* 0x0050036C */
extern ACP_tdxHandleOfObject g_hCollisionGeoObj;
extern ACP_tdxHandleOfObject g_hStaticCollisionGeoObj;

extern void fn_vCorrectActivationList(
   ZDX_tdxHandleToCsaList _p_stCsaList,long _lNumberOfState);

#define ZDX_M_ForEachZdxIndexListOfTypeInZoneSet(_ZoneType,_hZoneSet,_hZdxIndexList,_i) \
	LST2_M_StaticForEachElementOf(&_hZoneSet->hZdxIndexList, _hZdxIndexList, _i)

#endif
