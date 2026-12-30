#if !defined(__MecMatCharacteristics_TYPES__)
#define __MecMatCharacteristics_TYPES__

#include "acp_base.h"
#include "MTH/MTH3D.h"
#include "MEC/hMecMatC.h"

typedef struct DNM_stMecMatCharacteristics
{
	MTH_tdxReal m_xSlide;
	MTH_tdxReal m_xRebound;
} DNM_tdstMecMatCharacteristics;

#define DNM_M_xMatCharacteristicsGetSlide(_p_stMatCharacteristics) ((_p_stMatCharacteristics)->m_xSlide)
#define DNM_M_xMatCharacteristicsGetRebound(_p_stMatCharacteristics) ((_p_stMatCharacteristics)->m_xRebound)

#define DNM_M_xMatCharacteristicsSetSlide(_p_stMatCharacteristics,_xValue) (DNM_M_xMatCharacteristicsGetSlide(_p_stMatCharacteristics) = _xValue)
#define DNM_M_xMatCharacteristicsSetRebound(_p_stMatCharacteristics,_xValue) (DNM_M_xMatCharacteristicsGetRebound(_p_stMatCharacteristics) = _xValue)

#define DNM_M_MatCharacteristicsCopyClone(_p_stDst,_p_stSrc) (\
    DNM_M_xMatCharacteristicsSetSlide(_p_stDst,DNM_M_xMatCharacteristicsGetSlide(_p_stSrc)), \
    DNM_M_xMatCharacteristicsSetRebound(_p_stDst,DNM_M_xMatCharacteristicsGetRebound(_p_stSrc)))

struct DNM_stMecMatCharacteristics *DNM_fn_p_stMecMatCharacteristicsGiveBackSemantic(DNM_tdxHandleToMecMatCharacteristics _hMatCharacteristics);

void DNM_fn_vMecMatCharacteristicsInitDefault(DNM_tdstMecMatCharacteristics *_p_stMecMatCharacteristics);

#define C_SectionMecMatCharacteristicsDescription "MecMatCharacteristics"
#define C_EntryMecMatCharacteristicsChamp         "Champ"

#endif
