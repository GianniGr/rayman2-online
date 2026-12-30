#ifndef __U_MORPH_H__
#define __U_MORPH_H__

#define MORPH_C_MAX_GFX_LIST_SIZE (7500)

#include "PO/POHandl.h"
#include "PO/POStruc.h"

typedef struct MOR_stMorphStruct_
{
	ACP_tdxBool	bInUse;
	HIE_tdxHandleToSuperObject hActorSuperObject;
	ACP_tdxIndex               xStartIndexInObjectTable;
	ACP_tdxIndex               xEndIndexInObjectTable;
    unsigned char              ucMorphType;
	int                        iNbMillisecond;
	int                        iStart;
	int                        iEnd;
	int                        iStep;
	int                        iCurrent;
	ACP_tdxIndex               xChannelIndex;
	PO_tdxHandleToPhysicalObject hOriginalPhysicalObject;
	PO_tdxHandleToPhysicalObject p_stMorphPO;
} MOR_tdstMorphStruct;

void MOR_fn_vSaveOriginalPoints(MOR_tdstMorphStruct* _p_stMP,PO_tdxHandleToPhysicalObject _pPhysicalObject);

void MOR_fn_vRestoreOriginalPoints(MOR_tdstMorphStruct* _p_stMP,PO_tdxHandleToPhysicalObject _pPhysicalObject);

void MOR_fn_vPrepareMorphingPO(MOR_tdstMorphStruct* _p_stMP,PO_tdstPhysicalObject * _pPhysicalObject);

void MOR_fn_vCleanSuspendedMorphTasks();

#endif
