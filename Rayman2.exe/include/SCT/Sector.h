#ifndef RAYMAN2_SCT_SECTOR_H
#define RAYMAN2_SCT_SECTOR_H

#include "LST/LstDef2.h"
#include "SPO.h"
#include "SND/sndtype.h"
#include "SCT/SectHand.h"

LST2_M_DynamicUseListOf(SECT_tdxHandleOfElementLstCharacter);

LST2_M_StaticUseListOf(SECT_tdxHandleOfElementLstStaticLights);
LST2_M_DynamicUseListOf(SECT_tdxHandleOfElementLstDNMLights);

typedef struct SECT_tdstListOfSOCharacters_
{
	HIE_tdxHandleToSuperObject		hPointerOfCharacter;
	LST2_M_DynamicElementDeclaration(SECT_tdxHandleOfElementLstCharacter)
} SECT_tdstListOfSOCharacters;

struct SECT_tdstListOfStaticLights_
{
    struct GLI_tdstLight_ *hStaticLights;
    LST2_M_StaticElementDeclaration(SECT_tdxHandleOfElementLstStaticLights)
};

struct SECT_tdstListOfDNMLights_
{
    struct GLI_tdstLight_ *hDNMLights;
    LST2_M_DynamicElementDeclaration(SECT_tdxHandleOfElementLstDNMLights)
};

LST2_M_StaticUseListOf(SECT_tdxHandleOfElementLstSoundInteraction);
LST2_M_StaticUseListOf(SECT_tdxHandleOfElementLstActivityInteraction);
LST2_M_StaticUseListOf(SECT_tdxHandleOfElementLstCollisionInteraction);
LST2_M_StaticUseListOf(SECT_tdxHandleOfElementLstGraphicInteraction);
LST2_M_StaticUseListOf(SCT_tdxHandleOfLstSoundEvent);

struct SCT_tdstListOfSoundEvent_
{
    HIE_tdstSuperObject *hPointerOfSectorSO;
    SND_tduRefEvt uSoundEvent;
    LST2_M_StaticElementDeclaration(SCT_tdxHandleOfLstSoundEvent)
};

#define C_SECT_ModeLookOnly	2
#define C_SECT_ModeNormal	0

typedef struct SECT_tdstListOfSOSectorsInGraphicInteraction_
{
	short	wLevelOfDetail;

	char	cDisplayMode;

	HIE_tdstSuperObject *hPointerOfSectorSO;
	LST2_M_StaticElementDeclaration(SECT_tdxHandleOfElementLstGraphicInteraction)
} SECT_tdstListOfSOSectorsInGraphicInteraction;

typedef struct SECT_tdstListOfSOSectorsInCollisionInteraction_
{
	HIE_tdstSuperObject *hPointerOfSectorSO;
	LST2_M_StaticElementDeclaration(SECT_tdxHandleOfElementLstCollisionInteraction)
} SECT_tdstListOfSOSectorsInCollisionInteraction;

typedef struct SECT_tdstListOfSOSectorsInActivityInteraction_
{
	HIE_tdstSuperObject *hPointerOfSectorSO;
	LST2_M_StaticElementDeclaration(SECT_tdxHandleOfElementLstActivityInteraction)
} SECT_tdstListOfSOSectorsInActivityInteraction;

typedef struct SECT_tdstListOfSOSectorsInSoundInteraction_
{
	HIE_tdstSuperObject *hPointerOfSectorSO;
  long lVolume;
	LST2_M_StaticElementDeclaration(SECT_tdxHandleOfElementLstSoundInteraction)
} SECT_tdstListOfSOSectorsInSoundInteraction;

typedef struct SECT_tdstSector_
{
    LST2_M_DynamicAnchorDeclaration(SECT_tdxHandleOfElementLstCharacter)   stListOfCharacters;
    LST2_M_StaticAnchorDeclaration(SECT_tdxHandleOfElementLstStaticLights) stListOfStaticLights;
    LST2_M_DynamicAnchorDeclaration(SECT_tdxHandleOfElementLstDNMLights)   stListOfDNMLights;

	LST2_M_StaticAnchorDeclaration(SECT_tdxHandleOfElementLstGraphicInteraction) stListOfSectorsInGraphicInteraction;
	LST2_M_StaticAnchorDeclaration(SECT_tdxHandleOfElementLstCollisionInteraction) stListOfSectorsInCollisionInteraction;
	LST2_M_StaticAnchorDeclaration(SECT_tdxHandleOfElementLstActivityInteraction) stListOfSectorsInActivityInteraction;
	LST2_M_StaticAnchorDeclaration(SECT_tdxHandleOfElementLstSoundInteraction) stListOfSectorsInSoundInteraction;
	LST2_M_StaticAnchorDeclaration(SCT_tdxHandleOfLstSoundEvent) stListOfSoundEvent;

	MTH3D_tdstVector stMinMaxPoints [2];
	MTH_tdxReal		xZFar;

	ACP_tdxBool		xVirtual;
	char			cCameraType;
	char			cCounter;
	char			cPriority;

	void *pSkyVisualMaterial;
	unsigned char FogIntensity;
} SECT_tdstSector;

static
__inline HIE_tdxHandleToSuperObject SECT_GetCharacterInList(SECT_tdxHandleOfElementLstCharacter hCharacterList)
    { return(hCharacterList->hPointerOfCharacter); }

#define C_SectorMinPriority 0

static
__inline HIE_tdxHandleToSuperObject SECT_GetSectorInCollisionList(SECT_tdxHandleOfElementLstCollisionInteraction hCollisionList)
    { return(hCollisionList->hPointerOfSectorSO); }

static
__inline HIE_tdxHandleToSuperObject SECT_GetSectorInActivityList(SECT_tdxHandleOfElementLstActivityInteraction hActivityList)
    { return(hActivityList->hPointerOfSectorSO); }

static
__inline HIE_tdxHandleToSuperObject SECT_GetSectorInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction hGraphicList)
    { return(hGraphicList->hPointerOfSectorSO); }

static
__inline char SCT_fn_wGetModeInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction hGraphicList)
    { return(hGraphicList->cDisplayMode); }

static
__inline HIE_tdxHandleToSuperObject SECT_GetSectorInSoundList(SECT_tdxHandleOfElementLstSoundInteraction hSoundList)
    { return(hSoundList->hPointerOfSectorSO); }

static
__inline long SCT_fn_lGetVolumeInSoundList(SECT_tdxHandleOfElementLstSoundInteraction hSoundList)
    { return(hSoundList->lVolume); }

static
__inline HIE_tdxHandleToSuperObject SCT_fn_hGetSectorInSoundEventList(SCT_tdxHandleOfLstSoundEvent hSoundEventList)
    { return(hSoundEventList->hPointerOfSectorSO); }

static
__inline SND_tdxHandleToSoundEvent SCT_fn_uGetSoundEventInSoundEventList(SCT_tdxHandleOfLstSoundEvent hSoundEventList)
    { return(hSoundEventList->uSoundEvent.pstPtr); }

static
__inline char SECT_cGetCounterInSector(HIE_tdxHandleToSuperObject _hSector)
	{ return ((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->cCounter; }

static
__inline void SECT_vSetCounterInSector(HIE_tdxHandleToSuperObject _hSector, char _cCounter)
	{ ((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->cCounter = _cCounter; }

static
__inline SECT_tdxHandleOfElementLstCharacter SECT_fn_hGetFirstCharListInSector(HIE_tdxHandleToSuperObject _hSector)
    { return(LST2_M_DynamicGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfCharacters)); }

static
__inline SECT_tdxHandleOfElementLstCharacter SECT_fn_hGetNextCharListInSector(SECT_tdxHandleOfElementLstCharacter _hCharList)
    { return(LST2_M_DynamicGetNextElement( _hCharList)); }

static
__inline long  SECT_fn_lGetNbCharListInSector(HIE_tdxHandleToSuperObject _hSector)
    { return(LST2_M_DynamicGetNumberOfElements( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfCharacters)); }

static
__inline SECT_tdxHandleOfElementLstCollisionInteraction SECT_fn_hGetFirstCollisionNodeInCollisionList(HIE_tdxHandleToSuperObject _hSector)
    { return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInCollisionInteraction)); }

static
__inline SECT_tdxHandleOfElementLstCollisionInteraction SECT_fn_hGetNextCollisionNodeInCollisionList(SECT_tdxHandleOfElementLstCollisionInteraction _hCollNode)
    { return(LST2_M_StaticGetNextElement( _hCollNode)); }

static
__inline SECT_tdxHandleOfElementLstActivityInteraction SECT_fn_hGetFirstActivityNodeInActivityList(HIE_tdxHandleToSuperObject _hSector)
    { return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInActivityInteraction)); }

static
__inline SECT_tdxHandleOfElementLstActivityInteraction SECT_fn_hGetNextActivityNodeInActivityList(SECT_tdxHandleOfElementLstActivityInteraction _hActNode)
    { return(LST2_M_StaticGetNextElement( _hActNode)); }

static __inline SECT_tdxHandleOfElementLstGraphicInteraction SECT_fn_hGetFirstGraphicNodeInGraphicList(HIE_tdxHandleToSuperObject _hSector)
{
  return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInGraphicInteraction));
}

static __inline SECT_tdxHandleOfElementLstGraphicInteraction SECT_fn_hGetNextGraphicNodeInGraphicList(SECT_tdxHandleOfElementLstGraphicInteraction _GraphicNode)
{
  return(LST2_M_StaticGetNextElement( _GraphicNode));
}

static __inline SECT_tdxHandleOfElementLstSoundInteraction SECT_fn_hGetFirstSoundNodeInSoundList(HIE_tdxHandleToSuperObject _hSector)
{
  return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSectorsInSoundInteraction));
}

static __inline SECT_tdxHandleOfElementLstSoundInteraction SECT_fn_hGetNextSoundNodeInSoundList(SECT_tdxHandleOfElementLstSoundInteraction _hSoundNode)
{
  return(LST2_M_StaticGetNextElement( _hSoundNode));
}

static
__inline SCT_tdxHandleOfLstSoundEvent SCT_fn_hGetFirstSoundEventNodeInSoundEventList(HIE_tdxHandleToSuperObject _hSector)
    { return(LST2_M_StaticGetFirstElement( &((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSector))->stListOfSoundEvent)); }

static
__inline SCT_tdxHandleOfLstSoundEvent SCT_fn_hGetNextSoundEventNodeInSoundEventList(SCT_tdxHandleOfLstSoundEvent _hSoundEventNode)
    { return(LST2_M_StaticGetNextElement( _hSoundEventNode)); }

/* 0x0044B410 */
struct POS_stCompletePosition;
struct MTH3D_tdstVector_;

#endif
