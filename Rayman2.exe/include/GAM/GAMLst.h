#pragma once

#include "LST/LstDef2.h"
#include "GAM/GAMHandl.h"

LST2_M_DynamicUseListOf(tdxHandleToFamilyList);
LST2_M_StaticUseListOf(tdxHandleToState);
LST2_M_StaticUseListOf(tdxHandleToTransition);
LST2_M_StaticUseListOf(tdxHandleToProhibit);
LST2_M_StaticUseListOf(tdxHandleToObjectsTablesList);

LST2_M_DynamicUseListOf(tdxHandleToNodeCamera);

LST2_M_DynamicUseListOf(ALW_tdxHandleToModelList);

LST2_M_DynamicUseListOf(CHN_tdxHandleToMorphElement);

typedef struct tdstAChannel_ *CHN_tdxHandleToChannelArray;

typedef LST2_M_DynamicAnchorDeclaration(CHN_tdxHandleToMorphElement) *CHN_tdxHandleToMorphList;

LST2_M_DynamicUseListOf(tdxHandleToAlwaysActiveCharacterNode);
