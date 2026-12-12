#ifndef RAYMAN2_SCT_SECTEXT_H
#define RAYMAN2_SCT_SECTEXT_H

#ifdef WIN32
#include <windows.h>
#endif
#include "cpa_expt.h"
#include "SCT/Sector.h"
#include "GLD/GLD_Pub.h"
struct GLD_tdstViewportAttributes_;

/* 0x0044BE50 */
extern CPA_EXPORT HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *_SECT_hFatherSector,
																   MTH3D_tdstVector *_p_stAbsolutePosition);

#ifndef CODEWARRIOR
static
#endif
__inline HIE_tdstSuperObject *SECT_GetCharacterInList(SECT_tdxHandleOfElementLstCharacter hCharacterList)
    { return(hCharacterList->hPointerOfCharacter); }

#ifndef CODEWARRIOR
static
#endif
__inline HIE_tdstSuperObject *SECT_GetSectorInActivityList(SECT_tdxHandleOfElementLstActivityInteraction hActivityList)
    { return(hActivityList->hPointerOfSectorSO); }

#ifndef CODEWARRIOR
static
#endif
__inline HIE_tdstSuperObject *SECT_GetSectorInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction hGraphicList)
    { return(hGraphicList->hPointerOfSectorSO); }

#ifndef CODEWARRIOR
static
#endif
__inline char SCT_fn_wGetModeInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction hGraphicList)
    { return(hGraphicList->cDisplayMode); }

#ifndef CODEWARRIOR
static
#endif
__inline HIE_tdstSuperObject *SECT_GetSectorInSoundList(SECT_tdxHandleOfElementLstSoundInteraction hSoundList)
    { return(hSoundList->hPointerOfSectorSO); }

#ifndef CODEWARRIOR
static
#endif
__inline long SCT_fn_lGetVolumeInSoundList(SECT_tdxHandleOfElementLstSoundInteraction hSoundList)
    { return(hSoundList->lVolume); }

#ifndef CODEWARRIOR
static
#endif
__inline char SECT_cGetCounterInSector(HIE_tdstSuperObject *_hSector)
	{ return ((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->cCounter; }

#ifndef CODEWARRIOR
static
#endif
__inline SECT_tdxHandleOfElementLstCharacter SECT_fn_hGetFirstCharListInSector(HIE_tdstSuperObject *_hSector)
    { return(LST2_M_DynamicGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfCharacters)); }

#ifndef CODEWARRIOR
static
#endif
__inline SECT_tdxHandleOfElementLstCharacter SECT_fn_hGetNextCharListInSector(SECT_tdxHandleOfElementLstCharacter _hCharList)
    { return(LST2_M_DynamicGetNextElement( _hCharList)); }

#ifndef CODEWARRIOR
static
#endif
__inline SECT_tdxHandleOfElementLstActivityInteraction SECT_fn_hGetFirstActivityNodeInActivityList(HIE_tdstSuperObject *_hSector)
    { return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInActivityInteraction)); }

#ifndef CODEWARRIOR
static
#endif
__inline SECT_tdxHandleOfElementLstActivityInteraction SECT_fn_hGetNextActivityNodeInActivityList(SECT_tdxHandleOfElementLstActivityInteraction _hActNode)
    { return(LST2_M_StaticGetNextElement( _hActNode)); }

extern CPA_EXPORT BOOL SECT_fn_bIsInBorderBox (MTH3D_tdstVector *_p_stPosition, SECT_tdxHandleOfSectorObject _hSector);

/* 0x0044B740 */
extern CPA_EXPORT void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(
	MTH3D_tdstVector *_p_stAbsolutePositionOfCamera,
	GLD_tdhDevice _hDevice,
	GLD_tdhViewport _hViewport,
	struct GLD_tdstViewportAttributes_ *_p_stVpt,
	HIE_tdstSuperObject *_hSprObjSector ,
	long _lDrawMask
);

/* 0x0044C2C0 */
extern CPA_EXPORT ACP_tdxBool SECT_fn_bIsThisSectorVirtual (HIE_tdstSuperObject *_hSprObjSector);

extern CPA_EXPORT SECT_tdxHandleOfElementLstCharacter SECT_fn_hCreateElementLstCharacter(void);

/* 0x0044BCC0 */
extern CPA_EXPORT SECT_tdxHandleOfElementLstDNMLights SECT_fn_hCreateElementLstDNMLights(void);

extern CPA_EXPORT void SECT_fn_vGetMinPointInBorder (SECT_tdxHandleOfSectorObject _hSector,
													 MTH3D_tdstVector			 *_p_stMinPoint);

extern CPA_EXPORT void SECT_fn_vGetMaxPointInBorder (SECT_tdxHandleOfSectorObject _hSector,
													 MTH3D_tdstVector			 *_p_stMaxPoint);

MTH3D_tdstVector *SECT_fn_p_stGetMinPointInBorder(SECT_tdxHandleOfSectorObject _hSector);
MTH3D_tdstVector *SECT_fn_p_stGetMaxPointInBorder(SECT_tdxHandleOfSectorObject _hSector);

extern CPA_EXPORT void SECT_fn_vGetCenterOfBorder (SECT_tdxHandleOfSectorObject _hSector,
												   MTH3D_tdstVector			   *_p_stCenter);

/* 0x0044C2D0 */
extern CPA_EXPORT char fn_cGetSectorCameraType(HIE_tdstSuperObject *_hSector);

/* 0x0044C2E0 */
extern CPA_EXPORT MTH_tdxReal fn_xGetSectorZFar(HIE_tdstSuperObject *_hSprObjSector);

static __inline SECT_tdxHandleOfElementLstGraphicInteraction SECT_fn_hGetFirstGraphicNodeInGraphicList(HIE_tdstSuperObject *_hSector)
{
  return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInGraphicInteraction));
}

static __inline SECT_tdxHandleOfElementLstSoundInteraction SECT_fn_hGetFirstSoundNodeInSoundList(HIE_tdstSuperObject *_hSector)
{
  return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInSoundInteraction));
}

static __inline SECT_tdxHandleOfElementLstGraphicInteraction SECT_fn_hGetNextGraphicNodeInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction _GraphicNode)
{
  return(LST2_M_StaticGetNextElement( _GraphicNode));
}

static __inline SECT_tdxHandleOfElementLstSoundInteraction SECT_fn_hGetNextSoundNodeInSoundList(SECT_tdxHandleOfElementLstSoundInteraction _hSoundNode)
{
  return(LST2_M_StaticGetNextElement( _hSoundNode));
}

#ifndef CODEWARRIOR
static
#endif
__inline int SECT_fn_iGetNumberOfNodesInCollisionList(HIE_tdxHandleToSuperObject hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInCollisionInteraction);
}

#ifndef CODEWARRIOR
static
#endif
__inline int SECT_fn_iGetNumberOfNodesInActivityInteractionList(HIE_tdstSuperObject *hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInActivityInteraction);
}

#ifndef CODEWARRIOR
static
#endif
__inline int SECT_fn_iGetNumberOfNodesInGraphicInteractionList(HIE_tdstSuperObject *hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInGraphicInteraction);
}

#ifndef CODEWARRIOR
static
#endif
__inline int SECT_fn_iGetNumberOfNodesInSoundInteractionList(HIE_tdstSuperObject *hSector)
{
	return LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hSector))->stListOfSectorsInSoundInteraction);
}

#define SECT_M_ForEachCharListInSector(_hSector,_hCharList,_i) \
for														\
(														\
	_i=0,(_hCharList)=SECT_fn_hGetFirstCharListInSector(_hSector);		\
	_hCharList;									\
	_i++,_hCharList=SECT_fn_hGetNextCharListInSector(_hCharList)			\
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

#if defined(RAYMAN2_ADVANCED_SETTINGS)
/* SCT/Specif/SectLgt.c: the sector's lights for the map sent for its scenery's draw, in place of
   the RLI (docs/PLAN.md "VKL" L1); 0 lights and the mask unchanged with the setting off */
struct HIE_tdstSuperObject_;
short __cdecl SECT_fn_xSendStaticLightsToViewportForMap(void *_p_stVpt, struct HIE_tdstSuperObject_ *_hSprObjSector,
                                                        long *_p_lDrawMask);
/* SCT/Specif/SectMov.c: the luminous actors' lights sent to the viewport (docs/PLAN.md "Lights"
   L1); nothing with the setting off */
void __cdecl SECT_fn_vSendMovingLightsToViewport(void *_p_stVpt, MTH3D_tdstVector *_p_stCamera,
                                                 struct HIE_tdstSuperObject_ *_hSprObjSector);
void __cdecl SECT_fn_vActivateMovingLights(void);
long __cdecl SECT_fn_lMovingLightIndex(struct GLI_tdstLight_ *hLight);
void __cdecl SECT_fn_vMarkMovingLightTexture(void);
void __cdecl SECT_fn_vNoteMovingLightTexture(struct HIE_tdstSuperObject_ *_hActor);
#endif /* RAYMAN2_ADVANCED_SETTINGS */

#endif
