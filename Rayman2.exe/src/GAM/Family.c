#include "GAM/Family.h"
#include "GAM.h"

/* 0x004079B0 */
void __cdecl fn_vLastDesinitFamilyStructure(void)
{
    tdstFamily       *p_stThisFamily;
    tdstFamily       *p_stNextFamily;
    LST2_M_DynamicAnchorDeclaration(tdxHandleToFamilyList) *p_stFather;

    p_stThisFamily = g_stEngineStructure.hFamilyList.hFirstElementDyn;

    p_stNextFamily = (p_stThisFamily != NULL) ? p_stThisFamily->hNextBrotherDyn : NULL;
    while (p_stThisFamily != NULL)
    {
        if (p_stThisFamily->hNextBrotherDyn != NULL)
            p_stThisFamily->hNextBrotherDyn->hPrevBrotherDyn = p_stThisFamily->hPrevBrotherDyn;
        if (p_stThisFamily->hPrevBrotherDyn != NULL)
            p_stThisFamily->hPrevBrotherDyn->hNextBrotherDyn = p_stThisFamily->hNextBrotherDyn;
        p_stFather = p_stThisFamily->hFatherDyn;
        if (p_stFather != NULL)
        {
            p_stFather->lNumberOfElementsDyn = p_stFather->lNumberOfElementsDyn + -1;
            if (p_stThisFamily->hFatherDyn->hFirstElementDyn == p_stThisFamily)
                p_stThisFamily->hFatherDyn->hFirstElementDyn = p_stThisFamily->hNextBrotherDyn;
            if (p_stThisFamily->hFatherDyn->hLastElementDyn == p_stThisFamily)
                p_stThisFamily->hFatherDyn->hLastElementDyn = p_stThisFamily->hPrevBrotherDyn;
        }
        p_stThisFamily->hNextBrotherDyn = NULL;
        p_stThisFamily->hPrevBrotherDyn = NULL;
        p_stThisFamily->hFatherDyn = NULL;
        p_stThisFamily = p_stNextFamily;
        p_stNextFamily = (p_stNextFamily != NULL) ? p_stNextFamily->hNextBrotherDyn : NULL;
    }
}
#include "GAM/ZeMem.h"
#include "GAM/Micros.h"

void __cdecl fn_vDesinitFamilyStructureForPriority(unsigned char ucPriority)
{
	struct tdstFamilyList_ *p_stThisFamily,*p_stNextFamily;
	long i;

  LST2_M_DynamicForEachMovingElementOf(&g_stEngineStructure.hFamilyList,p_stThisFamily,p_stNextFamily,i)
  {
   if(p_stThisFamily->ucPriority==GAM_g_ucHLMMemoryBlock)
    LST2_M_DynamicIsolate(p_stThisFamily);
  }
}

/* 0x00407AA0 */
GEO_tdxHandleToBoundingSphere fn_vGetBoundingVolumeOfFamily(tdxHandleToFamilyList h_Family)
{
	return(h_Family->hBoundingSphere);
}

tdxHandleToObjectsTablesList __cdecl fn_hGetObjectsTableOfFamilyByIndex(tdxHandleToFamilyList _hFamily, ACP_tdxIndex _xIndex)
{
	ACP_tdxIndex xForMacro = 0;
	tdxHandleToObjectsTablesList hTable;

  LST2_M_StaticGetElementNumber(&(_hFamily->hForObjectsTablesList), hTable, _xIndex, xForMacro);

	return hTable;
}
