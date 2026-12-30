#include "acp_base.h"
#include <stddef.h>
#include "GAM/ObjType.h"

/* 0x00403604 */
void fn_vFirstInitObjectTypeStructure(void)
{
    LST2_M_DynamicInitAnchor(&g_stObjectTypes.hFamilyType);
    LST2_M_DynamicInitAnchor(&g_stObjectTypes.hModelType);
    LST2_M_DynamicInitAnchor(&g_stObjectTypes.hPersonalType);
}

void fn_vLastDesinitObjectTypeStructure(void)
{
}

/* 0x00407B00 */
char *fn_szFindPersonalTypeNameOfPersonalType(tdObjectType otType)
{
 tdhHandleToObjectTypeElement hHandleToObjectTypeElement;
 unsigned long i;

 LST2_M_DynamicGetElementNumber(&g_stObjectTypes.hPersonalType,hHandleToObjectTypeElement,(unsigned long)otType,i);

 if (hHandleToObjectTypeElement)
  return(hHandleToObjectTypeElement->szName);
 else
  return(NULL);
}
