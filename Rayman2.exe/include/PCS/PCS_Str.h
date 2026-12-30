#ifndef __PCSStruc_H__
#define __PCSStruc_H__

#include "HDL/HDL.h"

#ifdef PCS_MAIN

typedef struct tdstPhysicalCollSet_
{
   ACP_tdxHandleOfObject hZdm;
   ACP_tdxHandleOfObject hZdd;
   ACP_tdxHandleOfObject hZde;
   ACP_tdxHandleOfObject hZdr;

} tdstPhysicalCollSet;

#endif

#endif
