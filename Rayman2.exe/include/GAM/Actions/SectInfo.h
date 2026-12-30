#ifndef RAYMAN2_GAM_ACTIONS_SECTINFO_H
#define RAYMAN2_GAM_ACTIONS_SECTINFO_H

#include "GAM/InitEnum.h"

#if defined(D_SectInfo_StructureDefine)
typedef struct tdstSectInfo_
{

   HIE_tdstSuperObject *hCurrentSector;
   SECT_tdxHandleOfElementLstCharacter hNodeInSector;

   MTH3D_tdstVector stPreviousPosition;
} tdstSectInfo;
#endif

typedef struct tdstSectInfo_ * MS_tdxHandleToSectInfo;

/* 0x004122B0 */
struct tdstEngineObject_;
extern unsigned long fn_ulSectInfoSizeOf();
extern void fn_vSectInfoAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToSectInfo fn_h_SectInfoRealAlloc();
extern void fn_vSectInfoFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vSectInfoInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vSectInfoDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vSectInfoCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

/* 0x00419B90 */
extern HIE_tdxHandleToSuperObject fn_h_SectInfoGetCurrentSector(MS_tdxHandleToSectInfo h_SectInfo);

void __cdecl fn_vSectInfoSetCurrentSector(MS_tdxHandleToSectInfo h_SectInfo,HIE_tdxHandleToSuperObject hCurrentSector);

extern HIE_tdxHandleToSuperObject GAM_fn_hGetCurrentSector(HIE_tdxHandleToSuperObject _hCharacter);

extern void fn_vInsertObjectInSectorList(HIE_tdxHandleToSuperObject hSector,HIE_tdxHandleToSuperObject hCharacter);
/* 0x00412810 */
extern void fn_vRemoveObjectInSectorList(HIE_tdxHandleToSuperObject hCharacter);
/* 0x00412670 */
struct MTH3D_tdstVector_;
extern void fn_vSectInfoInitForSingleCharacter(HIE_tdxHandleToSuperObject hCharacter,struct MTH3D_tdstVector_ * hPosition);
/* 0x004128D0 */
extern void GAM_fn_vSectInfoTestChangeSectorForCharacter(HIE_tdxHandleToSuperObject _hCharacter);

extern HIE_tdstSuperObject * g_hCharacterLauchingSoundEvents;

void fn_vSectInfoLaunchEventsFromS1ToS2(HIE_tdxHandleToSuperObject _hSector1,HIE_tdxHandleToSuperObject _hSector2);

#endif
