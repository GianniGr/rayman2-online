#ifndef __GMTFUNCT_H__
#define __GMTFUNCT_H__

#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"

extern ACP_tdxHandleOfMaterial GMT_fn_hGetVisualMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern void GMT_fn_vSetVisualMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
												 ACP_tdxHandleOfMaterial _hVisualMat);

extern DNM_tdxHandleToMecMatCharacteristics GMT_fn_hGetMechanicsMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern SND_tdxHandleToSoundMaterial GMT_fn_hGetSoundMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern void GMT_fn_vSetSoundMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
												SND_tdxHandleToSoundMaterial _hSoundMat);

extern GMT_tdxHandleToCollideMaterial GMT_fn_hGetCollideMaterial(GMT_tdxHandleToGameMaterial _hGameMat);

extern void GMT_fn_vSetCollideMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
												  GMT_tdxHandleToCollideMaterial _hCollideMat);

extern short GMT_fn_wGetTypeOfCollideMaterial(GMT_tdxHandleToCollideMaterial _hCollideMat);

extern void GMT_fn_vSetTypeOfCollideMaterial(GMT_tdxHandleToCollideMaterial _hCollideMat,
														short wType);

extern GMT_tdxMask GMT_fn_hGetCollideMaterialIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat);

extern void GMT_fn_hSetCollideMaterialIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
															GMT_tdxMask wIdentifier);

#endif
