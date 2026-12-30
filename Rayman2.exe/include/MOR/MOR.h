#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM/PlayAnim.h"
#include "SPO/HieHand.h"

#define MORPH_STOPATEND                 1
#define MORPH_WAITATEND					2
#define MORPH_ROLLBACKATEND				3
#define MORPH_WAITATEND_ANIM			4

#define MAX_MORPH_TASKS                50

#include "MOR/Specif/morph.h"

/* 0x004435E0 */
ACP_tdxIndex MOR_fn_xPrepareMorph (HIE_tdxHandleToSuperObject _hActorSuperObject ,
                                   ACP_tdxIndex _xStartIndexInObjectTable , ACP_tdxIndex _xEndIndexInObjectTable   ,
								   int _iNbMillisecond , int _iStart , int _iEnd ,
                                   unsigned char _ucMorphType , ACP_tdxIndex _xChannelIndex);

ACP_tdxIndex MOR_fn_xStopMorph    (HIE_tdxHandleToSuperObject _hActorSuperObject , ACP_tdxIndex _xChannelNumber);

ACP_tdxIndex MOR_fn_xMorphing (HIE_tdxHandleToSuperObject _hActorSuperObject ,
                               ACP_tdxIndex _xStartIndexInObjectTable , ACP_tdxIndex _xEndIndexInObjectTable   ,
							   int _iRatio , ACP_tdxIndex _xChannelIndex);

/* 0x00443D60 */
void MOR_fn_vCleanMorph (MOR_tdstMorphStruct * _mp);

/* 0x00443F30 */
void MOR_fn_vRemoveAllMorphedObjects (void);

ACP_tdxBool MOR_fn_bIsChannelMorphed (HIE_tdxHandleToSuperObject _hActorSuperObject , ACP_tdxIndex _xChannelIndex);

/* 0x004440B0 */
void MOR_fn_vDoMorph(ACP_tdxIndex _xIndex);

/* 0x00444090 */
PO_tdxHandleToPhysicalObject __cdecl MOR_fn_hGetMorphedObject(ACP_tdxIndex _xIndex);

/* 0x00444030 */
ACP_tdxBool __cdecl MOR_fn_bRemoveMorphedObjectFromHierarchy(
    HIE_tdxHandleToSuperObject hSuperObject, PO_tdxHandleToPhysicalObject p_stPhysicalObjectToRemove,
    PO_tdxHandleToPhysicalObject p_stPhysicalObjectToPut);

/* 0x004440d0 */
struct GEO_tdstGeometricObject_;
ACP_tdxHandleOfObject __cdecl MOR_fn_xCopyGeometricObjectForMorph(GEO_tdstGeometricObject *_pGeometricObjectToCopy);
/* 0x004444a0 */
void __cdecl MOR_fn_vDeleteGeometricObject(ACP_tdxHandleOfObject *_ppGeometricObject);
/* 0x00444570 */
struct PO_tdstPhysicalObject_;
void __cdecl MOR_fn_vDeletePhysicalObject(struct PO_tdstPhysicalObject_ *_pPhysicalObject);
