#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "SPO.h"
#include "LST/LstDef2.h"
#include "GAM/GAMLst.h"
#include "PO/POHandl.h"

#define C_ucUnknownChannel  ((unsigned char)0xFF)
#define C_wMaskForZoom			((unsigned short)0x8000)

typedef struct tdstAChannel_
{
    HIE_tdstSuperObject  *hSupObject;
    HIE_tdstSuperObject  *hZoomSupObject;
    struct tdstAChannel_ *p_stNextActiveChannel;
    struct tdstAChannel_ *p_stFatherChannel;
    ACP_tdxBool           bControlledChannel;
    ACP_tdxBool           bActiveChannel;
} tdstAChannel;

static __inline CHN_tdxHandleToChannel fn_hGetCSOForChannel(
    CHN_tdxHandleToChannelArray hChannelArray, unsigned short uwChannel)
{
    return &hChannelArray[uwChannel];
}

static __inline
void fn_vPutSuperObjectInChannel(CHN_tdxHandleToChannelArray hChannelArray,unsigned short uwChannelNumber,HIE_tdxHandleToSuperObject hSO)
{

	hChannelArray[uwChannelNumber].hSupObject = hSO;
}

static __inline
HIE_tdxHandleToSuperObject fn_hGetSuperObjectInChannel(CHN_tdxHandleToChannelArray hChannelArray, unsigned short uwChannelNumber)
{
	return (hChannelArray) ? hChannelArray[uwChannelNumber].hSupObject : NULL;
}

static __inline
HIE_tdxHandleToSuperObject fn_hGetZoomSuperObjectInChannel(CHN_tdxHandleToChannelArray hChannelArray, unsigned short uwChannelNumber)
{
	return (hChannelArray) ? hChannelArray[uwChannelNumber].hZoomSupObject : NULL;
}

/* 0x004194D0 */
void __cdecl fn_vInitCSOList(CHN_tdxHandleToChannelArray *p_hChannelArray, unsigned long ulNumberOfChannels);

/* 0x00419510 */
void __cdecl fn_vFreeCSOList(CHN_tdxHandleToChannelArray *p_hChannelArray);

/* 0x00419580 */
void __cdecl fn_vUpdateSPOFlagsOfChannelForActivation(HIE_tdxHandleToSuperObject _hSOChannel, ACP_tdxBool _bActivate);

/* 0x00419530 */
struct tdstEngineObject_;
void __cdecl fn_vTakeControlOfChannel(struct tdstEngineObject_ *_hActor, unsigned short _uwChannel, ACP_tdxBool _bControlled);

/* 0x004195A0 */
void __cdecl fn_vActivateChannel(HIE_tdxHandleToSuperObject _hPerso, unsigned short _uwChannel, ACP_tdxBool _bActivate);

typedef struct tdstMorphChannelList_
{
    LST2_M_DynamicElementDeclaration(CHN_tdxHandleToMorphElement)
    unsigned short uwChannelNumber;
    ACP_tdxIndex   MorphListIndex;
} tdstMorphChannelList;

extern void fn_vInitMorphList(CHN_tdxHandleToMorphList *p_hMorphList);
/* 0x00419900 */
ACP_tdxIndex __cdecl fn_hMorphListIndex(CHN_tdxHandleToMorphList hMorphList, unsigned short uwChannel);
/* 0x00419710 */
void __cdecl fn_vPutMorphElementInChannel(CHN_tdxHandleToMorphList hMorphList, unsigned short uwChannel, ACP_tdxIndex IndexOfMorphList);
/* 0x00419860 */
void __cdecl fn_vRemoveChannelFromMorphList(CHN_tdxHandleToMorphList hMorphList, unsigned short uwChannel);
/* 0x00419690 */
void __cdecl fn_vFreeMorphList(CHN_tdxHandleToMorphList *p_hMorphList);
/* 0x00419940 */
PO_tdxHandleToPhysicalObject fn_hGetMorphedObjectInChannel (CHN_tdxHandleToMorphList hMorphList,unsigned short uwChannel);
