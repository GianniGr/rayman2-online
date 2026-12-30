#ifndef RAYMAN2_SCT_SECTEXT_H
#define RAYMAN2_SCT_SECTEXT_H

#include "cpa_std.h"
#include "SCT/Sector.h"
#include "GLD/GLD_Pub.h"
struct GLD_tdstViewportAttributes_;

/* 0x0044BE50 */
extern HIE_tdxHandleToSuperObject SECT_fn_hResearchInWhatSectorIAm(HIE_tdxHandleToSuperObject _SECT_hFatherSector,
																   MTH3D_tdstVector *_p_stAbsolutePosition);

extern BOOL SECT_fn_bIsInBorderBox (MTH3D_tdstVector *_p_stPosition, SECT_tdxHandleOfSectorObject _hSector);

extern void SCT_fn_vSendSectorWhereIAmToViewport(
	MTH3D_tdstVector *_p_stAbsolutePositionOfCamera,
  struct GLD_tdstViewportAttributes_ *_p_stVpt,
  HIE_tdxHandleToSuperObject _hSprObjSector ,
  long _lDrawMask
);

/* 0x0044B740 */
extern void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(
	MTH3D_tdstVector *_p_stAbsolutePositionOfCamera,
	GLD_tdhDevice _hDevice,
	GLD_tdhViewport _hViewport,
	struct GLD_tdstViewportAttributes_ *_p_stVpt,
	HIE_tdstSuperObject *_hSprObjSector ,
	long _lDrawMask
);

extern void SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(
	struct GLD_tdstViewportAttributes_ *_p_stVpt,
	HIE_tdxHandleToSuperObject _hSprObjSector
);

extern void SCT_fn_vTestChangeSectorWithHistory(
                                                            MTH3D_tdstVector *_p_stBeforeAbsolutePosition,
                                                            MTH3D_tdstVector *_p_stAfterAbsolutePosition,
                                                            HIE_tdxHandleToSuperObject *_p_hSectorSOWhereIWas
                                                          );

/* 0x0044ADB0 */
extern void SCT_fn_vInitMaterialForGoThrough(void);

/* 0x0044C2C0 */
extern ACP_tdxBool SECT_fn_bIsThisSectorVirtual (HIE_tdxHandleToSuperObject _hSprObjSector);

extern void SECT_fn_vIsolateCharListNode(SECT_tdxHandleOfElementLstCharacter);
extern void SECT_fn_vAddTailCharListNode(HIE_tdxHandleToSuperObject,SECT_tdxHandleOfElementLstCharacter);
extern void SECT_fn_vAddHeadCharListNode(HIE_tdxHandleToSuperObject,SECT_tdxHandleOfElementLstCharacter);

extern void SECT_fn_vIsolateDNMLightsListNode(SECT_tdxHandleOfElementLstDNMLights);
extern void SECT_fn_vAddTailDNMLightsListNode(HIE_tdxHandleToSuperObject,SECT_tdxHandleOfElementLstDNMLights);

extern SECT_tdxHandleOfElementLstCharacter SECT_fn_hCreateElementLstCharacter(void);

/* 0x0044BCC0 */
extern SECT_tdxHandleOfElementLstDNMLights SECT_fn_hCreateElementLstDNMLights(void);

extern void SECT_fn_vGetMinPointInBorder (SECT_tdxHandleOfSectorObject _hSector,
													 MTH3D_tdstVector			 *_p_stMinPoint);

extern void SECT_fn_vGetMaxPointInBorder (SECT_tdxHandleOfSectorObject _hSector,
													 MTH3D_tdstVector			 *_p_stMaxPoint);

MTH3D_tdstVector *SECT_fn_p_stGetMinPointInBorder(SECT_tdxHandleOfSectorObject _hSector);
MTH3D_tdstVector *SECT_fn_p_stGetMaxPointInBorder(SECT_tdxHandleOfSectorObject _hSector);

extern void SECT_fn_vGetCenterOfBorder (SECT_tdxHandleOfSectorObject _hSector,
												   MTH3D_tdstVector			   *_p_stCenter);

/* 0x0044C2D0 */
extern char fn_cGetSectorCameraType(HIE_tdxHandleToSuperObject _hSector);

/* 0x0044C2E0 */
extern MTH_tdxReal fn_xGetSectorZFar(HIE_tdxHandleToSuperObject _hSprObjSector);

static
__inline int SECT_fn_iGetNumberOfNodesInCollisionList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInCollisionInteraction);
}

static
__inline int SECT_fn_iGetNumberOfNodesInActivityInteractionList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInActivityInteraction);
}

static
__inline int SECT_fn_iGetNumberOfNodesInGraphicInteractionList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInGraphicInteraction);
}

static
__inline int SECT_fn_iGetNumberOfNodesInSoundInteractionList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInSoundInteraction);
}

static
__inline int SECT_fn_iGetNumberOfNodesInSoundEventList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSoundEvent);
}

#define SECT_M_ForEachCharListInSector(_hSector,_hCharList,_i) \
for														\
(														\
	_i=0,(_hCharList)=SECT_fn_hGetFirstCharListInSector(_hSector);		\
	_hCharList;									\
	_i++,_hCharList=SECT_fn_hGetNextCharListInSector(_hCharList)			\
)

#define SECT_M_ForEachXMovingCharListInSector(_hSector,_hCharList,_hNextCharList,_i) \
for														\
(														\
	_i=SECT_fn_lGetNbCharListInSector(_hSector),(_hCharList)=SECT_fn_hGetFirstCharListInSector(_hSector),\
	(_hNextCharList)=(_hCharList)?SECT_fn_hGetNextCharListInSector(_hCharList):NULL;		\
	_hCharList&&_i;									\
	_i--,_hCharList=_hNextCharList,_hNextCharList?_hNextCharList=SECT_fn_hGetNextCharListInSector(_hNextCharList):NULL		\
)

#define SECT_M_ForEachCollisionNodeInCollisionInteractionList(_hSector,_hCollList,_i) \
for														\
(														\
	_i=SECT_fn_iGetNumberOfNodesInCollisionList(_hSector), \
	(_hCollList)=SECT_fn_hGetFirstCollisionNodeInCollisionList(_hSector);		\
	_i>0; 									\
	_i--,(_hCollList)=SECT_fn_hGetNextCollisionNodeInCollisionList(_hCollList)			\
)

#define SECT_M_ForEachActivityNodeInActivityInteractionList(_hSector,_hActList,_i) \
for														\
(														\
	_i=SECT_fn_iGetNumberOfNodesInActivityInteractionList(_hSector), \
	(_hActList)=SECT_fn_hGetFirstActivityNodeInActivityList(_hSector);		\
	_i>0; 									\
	_i--,(_hActList)=SECT_fn_hGetNextActivityNodeInActivityList(_hActList)			\
)

#define SECT_M_ForEachGraphicNodeInGraphicInteractionList(_hSector,_hGraList,_i) \
for														\
(														\
	_i=SECT_fn_iGetNumberOfNodesInGraphicInteractionList(_hSector), \
	(_hGraList)=SECT_fn_hGetFirstGraphicNodeInGraphicList(_hSector);		\
	_i>0; 									\
	_i--,(_hGraList)=SECT_fn_hGetNextGraphicNodeInGraphicList(_hGraList)			\
)

#define SECT_M_ForEachSoundNodeInSoundInteractionList(_hSector,_hSoundList,_i) \
for														\
(														\
	_i=SECT_fn_iGetNumberOfNodesInSoundInteractionList(_hSector), \
	(_hSoundList)=SECT_fn_hGetFirstSoundNodeInSoundList(_hSector);		\
	_i>0; 									\
	_i--,(_hSoundList)=SECT_fn_hGetNextSoundNodeInSoundList(_hSoundList)			\
)
#define SCT_M_ForEachSoundEventNodeInSoundEventList(_hSector,_hSoundEventList,_i) \
for														\
(														\
	_i=SECT_fn_iGetNumberOfNodesInSoundEventList(_hSector), \
	(_hSoundEventList)=SCT_fn_hGetFirstSoundEventNodeInSoundEventList(_hSector);		\
	_i>0; 									\
	_i--,(_hSoundEventList)=SCT_fn_hGetNextSoundEventNodeInSoundEventList(_hSoundEventList)			\
)

#endif
