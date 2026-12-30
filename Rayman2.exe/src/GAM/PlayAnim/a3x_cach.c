#include "GAM/PlayAnim.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GAM/PlayAnim/Interpol/a3x_intn.h"
#include "GAM/Actions/3dData.h"
#include "TMP/Tmp_Ext.h"
#include "GEO/GeoMem.h"
#include "GEO.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "GAM/GameEng.h"
#include "MOR/MOR.h"

#include "GAM/ZdxStuff.h"
#include "GAM/PlayAnim/PlayEvts.h"
#include "GAM/ia_dnm.h"

#include "GAM/PlayAnim/Interpol/a3x_cach.h"

#include "GAM/PlayAnim/PlayAnim.h"
#include "GAM/Actions/StdGame.h"

/* 0x0040DF10 */
int g_bRealTimeAnimationLoad = 0;

#include "RND/RND_Main.h"

#define PLA_M_SuperObjectIsolate(hSO)                                               \
    do {                                                                            \
        if ((hSO)->hNextBrotherDyn != NULL)                                         \
            (hSO)->hNextBrotherDyn->hPrevBrotherDyn = (hSO)->hPrevBrotherDyn;       \
        if ((hSO)->hPrevBrotherDyn != NULL)                                         \
            (hSO)->hPrevBrotherDyn->hNextBrotherDyn = (hSO)->hNextBrotherDyn;       \
        if ((hSO)->hFatherDyn != NULL)                                              \
        {                                                                           \
            (hSO)->hFatherDyn->lNumberOfElementsDyn--;                                 \
            if ((hSO)->hFatherDyn->hFirstElementDyn == (hSO))                         \
                (hSO)->hFatherDyn->hFirstElementDyn = (hSO)->hNextBrotherDyn;         \
            if ((hSO)->hFatherDyn->hLastElementDyn == (hSO))                          \
                (hSO)->hFatherDyn->hLastElementDyn = (hSO)->hPrevBrotherDyn;          \
        }                                                                           \
        (hSO)->hNextBrotherDyn = NULL;                                              \
        (hSO)->hPrevBrotherDyn = NULL;                                              \
        (hSO)->hFatherDyn      = NULL;                                              \
    } while (0)

#define PLA_M_vDynamicIsolateSO(hElement)                                                       \
{                                                                                               \
    if ((hElement)->hNextBrotherDyn != NULL)                                                    \
        (hElement)->hNextBrotherDyn->hPrevBrotherDyn = (hElement)->hPrevBrotherDyn;             \
    if ((hElement)->hPrevBrotherDyn != NULL)                                                    \
        (hElement)->hPrevBrotherDyn->hNextBrotherDyn = (hElement)->hNextBrotherDyn;             \
    if ((hElement)->hFatherDyn != NULL)                                                         \
    {                                                                                           \
        (hElement)->hFatherDyn->lNumberOfElementsDyn--;                                            \
        if ((hElement)->hFatherDyn->hFirstElementDyn == (hElement))                               \
            (hElement)->hFatherDyn->hFirstElementDyn = (hElement)->hNextBrotherDyn;               \
        if ((hElement)->hFatherDyn->hLastElementDyn == (hElement))                                \
            (hElement)->hFatherDyn->hLastElementDyn = (hElement)->hPrevBrotherDyn;                \
    }                                                                                           \
    (hElement)->hNextBrotherDyn = NULL;                                                         \
    (hElement)->hPrevBrotherDyn = NULL;                                                         \
    (hElement)->hFatherDyn = NULL;                                                              \
}

#include "SPO/HieMacro.h"

#include "GAM/Family.h"
#define PLA_M_pFamilyStateFirstOf3dData(_h3d) \
    LST2_M_StaticGetFirstElement(&(((tdxHandleToFamilyList)((MS_tdxHandleTo3dData)(_h3d))->h_Family)->hForStateArray))

/* 0x004192E0 */
tdstA3dGENERAL *__cdecl fn_p_GetA3dGENERAL(unsigned short uwNumOfA3dGENERAL, unsigned long ulFrameNumber)
{
    (void)ulFrameNumber;
    return &p_stA3dGENERAL[uwNumOfA3dGENERAL & 0xffff];
}
