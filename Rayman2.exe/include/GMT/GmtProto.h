#ifndef __GMTPROTO_H__
#define __GMTPROTO_H__

#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"

typedef	struct GMT_tdstCollideMaterial_
{
	short			wTypeOfZone;
	GMT_tdxMask		xIdentifier;
} GMT_tdstCollideMaterial;

typedef struct GMT_tdstGameMaterial_
{
	ACP_tdxHandleOfMaterial					hVisualMaterial ;
	DNM_tdxHandleToMecMatCharacteristics	hMechanicsMaterial ;
	SND_tdxHandleToSoundMaterial			hSoundMaterial;
	GMT_tdxHandleToCollideMaterial			hCollideMaterial ;

} GMT_tdstGameMaterial ;

#define GMT_C_InvalidSoundMaterial ((SND_tdxHandleToSoundMaterial)(-1))
#define GMT_C_InvalidCollideMaterial ((GMT_tdxHandleToCollideMaterial)(-1))
#define GMT_C_ulInvalidHandle ((GMT_tdxHandleToGameMaterial)(uintptr_t)0xcdcdcdcd)

#define	GMT_C_wZDM (short)0
#define GMT_C_wZDR (short)1
#define GMT_C_wZDE (short)2
#define GMT_C_wZDD (short)3

extern void GMT_fn_vInitFor3DOS();
extern void GMT_fn_vInitForA3D();

extern void GMT_fn_vInitGameMaterialErrorAndMemory(void);

extern GMT_tdxHandleToGameMaterial GMT_fn_hCreateGameMaterial(void);

extern void GMT_fn_vDestroyGameMaterial(GMT_tdxHandleToGameMaterial _hOld);

extern void GMT_fn_vCopyGameMaterial(GMT_tdxHandleToGameMaterial _hDst, GMT_tdxHandleToGameMaterial _hSrc);

extern unsigned long GMT_fn_b_ulIsValid(GMT_tdxHandleToGameMaterial _hMaterial);

extern void GMT_fn_vInvalidate(GMT_tdxHandleToGameMaterial* _p_hOld);

extern GMT_tdxHandleToCollideMaterial GMT_fn_hCreateCollideMaterial(void);

extern void GMT_fn_vDestroyCollideMaterial(GMT_tdxHandleToCollideMaterial* _p_hOld);

extern void GMT_fn_vCopyCollideMaterial(GMT_tdxHandleToCollideMaterial _hDst, GMT_tdxHandleToCollideMaterial _hSrc);

extern void GMT_fn_vSetCollideMaterialTypeOfIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
									unsigned short _uwType);

extern void GMT_fn_vResetCollideMaterialTypeOfIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
									unsigned short _uwType);

extern ACP_tdxBool GMT_fn_xTestCollideMaterialTypeOfIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
									unsigned short _uwType);

extern void GMT_fn_vSetCollideIdentifierTypeOfGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
													unsigned short _uwType);

extern void GMT_fn_vResetCollideIdentifierTypeOfGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
													unsigned short _uwType);

extern ACP_tdxBool GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
														unsigned short _uwType);

extern ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
														GMT_tdxMask _xType);

extern ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
																	GMT_tdxMask _xType);

extern GMT_tdxMask GMT_fn_xCombineMask(GMT_tdxMask _xMaskA,GMT_tdxMask _xMaskB);

extern void GMT_fn_vSetEntireMask(GMT_tdxMask* _p_xMask);

extern void GMT_fn_vResetEntireMask(GMT_tdxMask* _p_xMask);

char * GMT_fn_p_szZdmMaskToName(GMT_tdxMask _xMask);

unsigned long GMT_fn_ulGetStructureSize();

extern ACP_tdxHandleOfTexture GMT_fn_xGetOneTextureFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
															 long _llNumberOfAnimatedTexture);

extern void GMT_fn_vUnLockTextureFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern long GMT_fn_lGetCurrentFrameOfAnimatedTexturesFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern void GMT_fn_vSetCurrentFrameOfAnimatedTexturesFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat, long _lTextureNumber);

extern long GMT_fn_lGetNumberOfAnimatedTexturesFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

#endif
