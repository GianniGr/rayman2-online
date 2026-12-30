#ifndef MGT_SPECIF_PC_MGT_H
#define MGT_SPECIF_PC_MGT_H

#include "acp_base.h"
#include "MGT/MGTStruc.h"

struct HIE_tdstSuperObject_;
struct tdstMSMagnet_;

/* 0x0050AC40 */
extern MGT_tdstModifiedObject *MGT_g_aDEF_hModifiedObjects[20];
extern short MGT_g_xMaxIndexOfActivatedMagnet;
extern short MGT_g_xMaxIndexOfModifiedObject;
extern struct HIE_tdstSuperObject_ *MGT_g_aDEF_hActivatedMagnets[8];

void __cdecl MGT_fn_vUpdateModifiedObjectsList(void);

void __cdecl MGT_fn_vUpdateInfluence(struct tdstMSMagnet_ *p_target, ACP_tdxBool);

void __cdecl MGT_fn_vSetMagnetModificationUse(struct tdstMSMagnet_ *p_target, ACP_tdxBool bUsed);

/* 0x00440D20 */
void __cdecl MGT_fn_vUpdateActivatedMagnetsList(void);

/* 0x00440C60 */
void __cdecl MGT_fn_vDeleteMagnetFromMagnetList(short sMagnetIdx);
void __cdecl MGT_fn_vDeleteMSMagnetIfNeeded(short sMagnetIdx);
void __cdecl MGT_fn_vComputeInfluence(struct HIE_tdstSuperObject_ *hMagnetSO, struct tdstMSMagnet_ *p_stTarget, short sMagnetIdx);

/* 0x00441FC0 */
void __cdecl MGT_fn_vDeleteMagnetModificationToModifiedObject(MGT_tdstMagnetModification *p_stMod);
void __cdecl MGT_fn_vAddMagnetModificationToModifiedObject(MGT_tdstMagnetModification *p_stMod);
void __cdecl MGT_fn_vDeleteModifiedObject(short sModuleIdx);
void __cdecl MGT_fn_vDeleteMagnetModification(MGT_tdstMagnetModification *p_stMod);
MGT_tdstMagnetModification *__cdecl MGT_fn_hCreateMagnetModification(short sActivatedMagnet, short sModuleIdx);

void __cdecl MGT_fn_hDeleteIfExistsMagnetModification(short sModuleIdx, short sSubTag);
void __cdecl MGT_fn_vDeleteModifiedObjectIfNeeded(short sModuleIdx);
MGT_tdstMagnetModification *__cdecl MGT_fn_hFindOrAddMagnetModification(short sSubTag, short sModuleIdx, void *p_stGeo);
void __cdecl MGT_fn_vClearModifiedPointsOfMagnetModification(void *p_stSub);
void __cdecl MGT_fn_vClearInfluencedPointsOfMagnetModification(void *p_stSub);
unsigned char __cdecl MGT_fn_bIsExistModifiedPointsOnMagnetModification(void *p_stSub);

#endif
