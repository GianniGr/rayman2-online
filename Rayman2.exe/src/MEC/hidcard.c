#include "MEC.h"
#include "MEC/hIdCard.h"
#include "MEC/mbase.h"

DNM_tdeMechanicsID DNM_fn_eIdentityCardGetType(DNM_tdxHandleToMecIdentityCard _hCurrent)
{

  return DNM_M_eBaseIdCardGetIdentity((DNM_tdstMecBaseIdCard*)(_hCurrent));
}
