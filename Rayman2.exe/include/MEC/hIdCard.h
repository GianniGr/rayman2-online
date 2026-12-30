#ifndef __HIDCARD_H__
#define __HIDCARD_H__

#include "acp_base.h"

#include "HDL/HDL.h"
#include "MEC/dnmmecid.h"

  extern void DNM_fn_vInvalidateIdentityCard(DNM_tdxHandleToMecIdentityCard *_p_hIdentityCard);

  extern ACP_tdxBool DNM_fn_bIsIdentityCardValid(DNM_tdxHandleToMecIdentityCard _hIdentityCard);

  extern DNM_tdxHandleToMecIdentityCard DNM_fn_xIdentityCardCreate(DNM_tdeMechanicsID _eType);

  extern void DNM_fn_vIdentityCardDestroy(DNM_tdxHandleToMecIdentityCard _hOld);

  extern void DNM_fn_vIdentityCardCopy(DNM_tdxHandleToMecIdentityCard _hDst,DNM_tdxHandleToMecIdentityCard _hSrc);

  DNM_tdeMechanicsID DNM_fn_eIdentityCardGetType(DNM_tdxHandleToMecIdentityCard _hCurrent);

#endif
