/*
 =======================================================================================
  Name        : WideVS.c
  Description : level data for targets with wide pointers: the visual sets, built from the
                32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original
                engine's console loader: PO/Specif/VSLoad.c, fn_h_LoadVisualSet)

  The console loader creates the visual set with its LOD count and sets each LOD's threshold
  and geometric object. The PC's image holds the visual set itself: the thresholds and the LOD
  list as arrays, and a table of received light intensities (RLI) besides.
 =======================================================================================
 */

#include <string.h>

#include "GEO.h"
#include "GLI/VisuS_st.h"
#include "GAM/Specif/WideLoad.h"

/* GEO_tdstVisualSet, retail layout (0x18 bytes; the word after the LOD count is padding, 0 in
   every image) */
#define C_ulVisualSetLastDistance       0x00
#define C_ulVisualSetNbLodDefinitions   0x04
#define C_ulVisualSetThresholdsTable    0x08
#define C_ulVisualSetLodDefinitions     0x0C
#define C_ulVisualSetRLI                0x10
#define C_ulVisualSetNumberOfRLI        0x14

GEO_tdstVisualSet *fn_h_LoadVisualSet(SNA_tdxWideAddress _xVisualSet)
{
    GEO_tdstVisualSet *hVisualSet;
    SNA_tdxWideAddress xList;
    struct GEO_tdstGeometricObject_ **d_hLod;
    ACP_tdxHandleToRadiosity *d_hRLI;
    void **d_p_vOld;
    long lIndex;

    if (_xVisualSet == 0)
        return NULL;
    hVisualSet = (GEO_tdstVisualSet *)SNA_fn_p_vWideFind(_xVisualSet, eWideKindVisualSet);
    if (hVisualSet != NULL)
        return hVisualSet;
    hVisualSet = (GEO_tdstVisualSet *)SNA_fn_p_vWideAlloc(_xVisualSet, sizeof(GEO_tdstVisualSet));
    if (hVisualSet == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xVisualSet, eWideKindVisualSet, hVisualSet);

    hVisualSet->xLastDistance = SNA_fn_fWideReadFloat(_xVisualSet + C_ulVisualSetLastDistance);
    hVisualSet->xNbLodDefinitions = (ACP_tdxIndex)SNA_fn_uwWideReadWord(_xVisualSet + C_ulVisualSetNbLodDefinitions);
    hVisualSet->lNumberOfRLI = SNA_fn_lWideReadLong(_xVisualSet + C_ulVisualSetNumberOfRLI);
    hVisualSet->d_xThresholdsTable = GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xVisualSet + C_ulVisualSetThresholdsTable),
        hVisualSet->xNbLodDefinitions > 0 ? (unsigned long)hVisualSet->xNbLodDefinitions : 0);

    /* the LODs' geometric objects */
    xList = SNA_fn_xWideReadPointer(_xVisualSet + C_ulVisualSetLodDefinitions);
    d_hLod = (struct GEO_tdstGeometricObject_ **)GAM_fn_d_p_vWideNewPointers(
        xList, hVisualSet->xNbLodDefinitions > 0 ? (unsigned long)hVisualSet->xNbLodDefinitions : 0, &d_p_vOld);
    hVisualSet->d_p_stLodDefinitions = d_hLod != NULL ? d_hLod : (struct GEO_tdstGeometricObject_ **)d_p_vOld;
    for (lIndex = 0; d_hLod != NULL && lIndex < hVisualSet->xNbLodDefinitions; lIndex++)
        d_hLod[lIndex] = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(xList + 4 * (unsigned long)lIndex));

    /* the RLI table */
    xList = SNA_fn_xWideReadPointer(_xVisualSet + C_ulVisualSetRLI);
    d_hRLI = (ACP_tdxHandleToRadiosity *)GAM_fn_d_p_vWideNewPointers(
        xList, hVisualSet->lNumberOfRLI > 0 ? (unsigned long)hVisualSet->lNumberOfRLI : 0, &d_p_vOld);
    hVisualSet->d_hRLI = d_hRLI != NULL ? d_hRLI : (ACP_tdxHandleToRadiosity *)d_p_vOld;
    for (lIndex = 0; d_hRLI != NULL && lIndex < hVisualSet->lNumberOfRLI; lIndex++)
        d_hRLI[lIndex] = fn_h_LoadRLI(SNA_fn_xWideReadPointer(xList + 4 * (unsigned long)lIndex));
    return hVisualSet;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GEO_fn_vWideCheckVisualSet(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstVisualSet *p_stN = (GEO_tdstVisualSet *)_p_vNative;
    GEO_tdstVisualSet *p_stE = (GEO_tdstVisualSet *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, xLastDistance);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbLodDefinitions);
    GAM_M_vWideCheckValue(p_stN, p_stE, lNumberOfRLI);
    if (p_stN->xNbLodDefinitions != p_stE->xNbLodDefinitions || p_stN->lNumberOfRLI != p_stE->lNumberOfRLI)
        return;
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xThresholdsTable, p_stE->xNbLodDefinitions, eWideKindReals);
    GAM_M_vWideCheckPointers(p_stN, p_stE, d_p_stLodDefinitions, p_stE->xNbLodDefinitions, eWideKindGeometricObject);
    GAM_M_vWideCheckPointers(p_stN, p_stE, d_hRLI, p_stE->lNumberOfRLI, eWideKindRLI);
}
