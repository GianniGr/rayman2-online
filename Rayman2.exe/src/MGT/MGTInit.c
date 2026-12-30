#include "MGT/MGT.h"
#include "MGT/Specif/PC_MGT.h"
#include "POS.h"
#define D_MSMagnet_StructureDefine
#include "GAM/Actions/MSMag.h"
#include "GAM.h"

void __cdecl MGT_fn_vLastDesInitMagnet(void)
{
    short sIdx;
    MGT_tdstModifiedObject **pp_stObj;
    int iSlot;
    int iRemain;

    sIdx = 0;
    pp_stObj = MGT_g_aDEF_hModifiedObjects;
    if (0 < MGT_g_xMaxIndexOfModifiedObject) {
        do {
            if (*pp_stObj != (MGT_tdstModifiedObject *)0) {
                iSlot = 0;
                iRemain = MGT_MAX_NUMBEROF_MAGNETS;
                do {
                    if ((*pp_stObj)->aDEF_hMagnet[iSlot] != (MGT_tdstMagnetModification *)0)
                        MGT_fn_vDeleteMagnetModification((*pp_stObj)->aDEF_hMagnet[iSlot]);
                    iSlot = iSlot + 1;
                    iRemain = iRemain - 1;
                } while (iRemain != 0);
                MGT_fn_vDeleteModifiedObject(sIdx);
            }
            sIdx = (short)(sIdx + 1);
            pp_stObj = pp_stObj + 1;
        } while (sIdx < MGT_g_xMaxIndexOfModifiedObject);
    }
    MGT_g_xMaxIndexOfModifiedObject = 0;
    MGT_fn_vUpdateActivatedMagnetsList();
}

/* 0x00440B50 */
void __cdecl MGT_fn_vAddObjectToMagnetList(struct HIE_tdstSuperObject_ *p_stObject)
{
    ACP_tdxIndex            xFree;
    ACP_tdxIndex            xIndex;
    MS_tdxHandleToMSMagnet  hMSMagnet;

    xFree = MGT_g_xMaxIndexOfActivatedMagnet;
    for (xIndex = 0; xIndex < MGT_g_xMaxIndexOfActivatedMagnet; xIndex++)
    {
        if (MGT_g_aDEF_hActivatedMagnets[xIndex] == p_stObject)
        {
            xFree = xIndex;
            break;
        }
        if (xFree == MGT_g_xMaxIndexOfActivatedMagnet && MGT_g_aDEF_hActivatedMagnets[xIndex] == NULL)
            xFree = xIndex;
    }

    if (xFree != MGT_MAX_NUMBEROF_MAGNETS)
    {
        MGT_g_aDEF_hActivatedMagnets[xFree] = p_stObject;
        if (xFree == MGT_g_xMaxIndexOfActivatedMagnet)
            MGT_g_xMaxIndexOfActivatedMagnet++;
        hMSMagnet = M_GetMSHandle(p_stObject, MSMagnet);
        if (hMSMagnet != NULL)
        {
            fn_vMSMagnetSetStatus(hMSMagnet, MAGNETGROWING);
            POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_stObject), fn_hMSMagnetGetPosition(hMSMagnet));
            MGT_fn_vComputeInfluence(p_stObject, hMSMagnet, xFree);
        }
    }
}

/* 0x0040C0C0 */
void __cdecl MGT_fn_vDeleteObjectFromMagnetList(struct HIE_tdstSuperObject_ *p_stObject)
{
    short sIdx;

    for (sIdx = 0; sIdx < MGT_g_xMaxIndexOfActivatedMagnet; sIdx++) {
        if (MGT_g_aDEF_hActivatedMagnets[sIdx] == p_stObject) {
            MGT_g_aDEF_hActivatedMagnets[sIdx] = NULL;

            if ((short)(MGT_g_xMaxIndexOfActivatedMagnet - 1) != 0)
                MGT_g_xMaxIndexOfActivatedMagnet--;

            fn_vMSMagnetSetStatus(M_GetMSHandle(p_stObject, MSMagnet), 0);
            return;
        }
    }
}

/* 0x00440C60 */
void __cdecl MGT_fn_vDeleteMagnetFromMagnetList(short sMagnetIdx)
{
    short sCount;

    sCount = MGT_g_xMaxIndexOfActivatedMagnet;
    MGT_g_aDEF_hActivatedMagnets[sMagnetIdx] = NULL;
    if ((int)sMagnetIdx == (int)sCount - 1) {
        MGT_g_xMaxIndexOfActivatedMagnet = (short)(MGT_g_xMaxIndexOfActivatedMagnet - 1);
    }
}

/* 0x00440C90 */
void __cdecl MGT_fn_vDeleteMSMagnetIfNeeded(short sMagnetIdx)
{
    MS_tdxHandleToMSMagnet hTarget;
    short         sSlot;
    unsigned char ucStatus;

    hTarget = M_GetMSHandle(MGT_g_aDEF_hActivatedMagnets[sMagnetIdx], MSMagnet);
    if (hTarget != NULL) {
        for (sSlot = 0; sSlot < MGT_MAX_NUMBEROF_MODIFIEDOBJECTS; sSlot++) {
            if (fn_hMSMagnetGetMagnetModification(hTarget, sSlot) != (MGT_tdstMagnetModification *)0)
                break;
        }
        if (sSlot != MGT_MAX_NUMBEROF_MODIFIEDOBJECTS)
            return;
        ucStatus = fn_lMSMagnetGetStatus(hTarget);
        if (ucStatus != 3)
            return;
        fn_vMSMagnetSetStatus(hTarget, 0);
    }
    MGT_fn_vDeleteMagnetFromMagnetList(sMagnetIdx);
}

/* 0x00440CF0 */
void __cdecl MGT_fn_vUpdateModifiedObjectsList(void)
{
    short                    sIdx     = 0;
    MGT_tdstModifiedObject **pp_stObj = MGT_g_aDEF_hModifiedObjects;

    if (0 < MGT_g_xMaxIndexOfModifiedObject) {
        do {
            if (*pp_stObj != 0)
                MGT_fn_vDeleteModifiedObjectIfNeeded(sIdx);
            sIdx = (short)(sIdx + 1);
            pp_stObj++;
        } while ((short)sIdx < MGT_g_xMaxIndexOfModifiedObject);
    }
}

/* 0x00440D20 */
void __cdecl MGT_fn_vUpdateActivatedMagnetsList(void)
{
    short   sIdx;
    struct HIE_tdstSuperObject_ **pp_stActive;
    MS_tdxHandleToMSMagnet hTarget;

    sIdx = 0;
    pp_stActive = MGT_g_aDEF_hActivatedMagnets;
    if (0 < MGT_g_xMaxIndexOfActivatedMagnet) {
        do {
            if (*pp_stActive != NULL) {
                hTarget = M_GetMSHandle(*pp_stActive, MSMagnet);
                MGT_fn_vDeleteMSMagnetIfNeeded(sIdx);
                if (hTarget != NULL) {
                    fn_vMSMagnetSetStrengthModification(hTarget, 0);
                    fn_vMSMagnetSetNearFarModification(hTarget, 0);
                }
            }
            sIdx = (short)(sIdx + 1);
            pp_stActive++;
        } while (sIdx < MGT_g_xMaxIndexOfActivatedMagnet);
    }
}
