#include "cpa_std.h"
#include "MEC/MecMatCa.h"

/* 0x00435E80 */
void DNM_fn_vInvalidateMatCharacteristics(DNM_tdxHandleToMecMatCharacteristics *_p_hMatCharacteristics)
{

    *_p_hMatCharacteristics = NULL;
}

/* 0x00435E90 */
ACP_tdxBool DNM_fn_bIsMatCharacteristicsValid(DNM_tdxHandleToMecMatCharacteristics _hMatCharacteristics)
{
    return _hMatCharacteristics != NULL;
}
