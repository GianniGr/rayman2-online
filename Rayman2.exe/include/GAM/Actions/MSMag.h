#if !defined(__MSMagnet_H__)
#define __MSMagnet_H__

#pragma once

#include "GAM/Header.h"
#include "MTH/MTH3D.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM/InitEnum.h"
struct tdstEngineObject_;   /* file scope: the prototypes below name it */

#undef EXTERN
#define EXTERN extern

#include "MGT/MGTStruc.h"

#define MAGNETOFF			0
#define MAGNETON			1
#define MAGNETGROWING		2
#define MAGNETRECOVERING	3

#define MAGNET_STRENGTH_MODIFIED	1
#define MAGNET_NEARFAR_MODIFIED		2
#define MAGNET_POSITION_MODIFIED	4

#if defined(D_MSMagnet_StructureDefine)
struct tdstMSMagnet_
{
	MTH_tdxReal					xFar;
	MTH_tdxReal					xNear;
	MTH_tdxReal					xStrength;
	unsigned char				status;

	MTH3D_tdstVector			stPosition;
	unsigned long				ulDuration;

	ACP_tdxIndex						xMaxIndexOfMagnetModification;
	MGT_tdxHandleToMagnetModification	d_hMagnetModification[MGT_MAX_NUMBEROF_MODIFIEDOBJECTS];

	unsigned char				ucModifiedFlags;
};
#endif

typedef struct tdstMSMagnet_ * MS_tdxHandleToMSMagnet;

#define C_SectionMSMagnetDescription	"MSMagnet"
#define C_EntryMSMagnetChamp            "Champ"
#define C_EntryMagnetStatus             "Status"
#define C_EntryMagnetFar                "Far"
#define C_EntryMagnetNear               "Near"
#define C_EntryMagnetStrength           "Strength"
#define C_EntryMagnetDuration           "Duration"

extern unsigned long fn_ulMSMagnetSizeOf();
extern void fn_vMSMagnetAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToMSMagnet fn_h_MSMagnetRealAlloc();
extern void fn_vMSMagnetFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vMSMagnetInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSMagnetDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSMagnetCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

extern MTH_tdxReal	fn_xMSMagnetGetFar(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void			fn_vMSMagnetSetFar(MS_tdxHandleToMSMagnet h_MSMagnet,MTH_tdxReal xValue);

extern MTH_tdxReal	fn_xMSMagnetGetNear(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void			fn_vMSMagnetSetNear(MS_tdxHandleToMSMagnet h_MSMagnet,MTH_tdxReal xValue);

extern MTH_tdxReal	fn_xMSMagnetGetStrength(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void			fn_vMSMagnetSetStrength(MS_tdxHandleToMSMagnet h_MSMagnet,MTH_tdxReal xValue);

extern unsigned char fn_lMSMagnetGetStatus(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void			fn_vMSMagnetSetStatus(MS_tdxHandleToMSMagnet h_MSMagnet,unsigned char xValue);

extern void			fn_vMSMagnetAddMagnetModification(MS_tdxHandleToMSMagnet h_MSMagnet, MGT_tdxHandleToMagnetModification h_MagnetModif );
extern void			fn_vMSMagnetDeleteMagnetModification(MS_tdxHandleToMSMagnet h_MSMagnet, MGT_tdxHandleToMagnetModification h_MagnetModif );
extern MGT_tdxHandleToMagnetModification fn_hMSMagnetGetMagnetModification(MS_tdxHandleToMSMagnet h_MSMagnet, ACP_tdxIndex xIndex );
extern ACP_tdxIndex	fn_xMSMagnetGetMaxIndexOfMagnetModification(MS_tdxHandleToMSMagnet h_MSMagnet);

extern MTH3D_tdstVector *fn_hMSMagnetGetPosition(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void fn_vMSMagnetSetPosition(MS_tdxHandleToMSMagnet h_MSMagnet,MTH3D_tdstVector *stPosition);

extern unsigned long		fn_ulMSMagnetGetDuration(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void				fn_vMSMagnetSetDuration(MS_tdxHandleToMSMagnet h_MSMagnet,unsigned long ulDuration);
extern void				fn_vMSMagnetSetNearFarModification(MS_tdxHandleToMSMagnet h_MSMagnet,ACP_tdxBool _bModified);
extern ACP_tdxBool		fn_bMSMagnetIsNearFarModified(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void				fn_vMSMagnetSetStrengthModification(MS_tdxHandleToMSMagnet h_MSMagnet,ACP_tdxBool _bModified);
extern ACP_tdxBool		fn_bMSMagnetIsStrengthModified(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void				fn_vMSMagnetSetPositionModification(MS_tdxHandleToMSMagnet h_MSMagnet,ACP_tdxBool _bModified);
extern ACP_tdxBool		fn_bMSMagnetIsPositionModified(MS_tdxHandleToMSMagnet h_MSMagnet);

extern void fn_vMSMagnetInitValueSAI(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void fn_vMSMagnetSavedValueSAI(MS_tdxHandleToMSMagnet h_MSMagnet);
extern void fn_vMSMagnetFreeInitValueSAI(MS_tdxHandleToMSMagnet h_MSMagnet);

#endif
