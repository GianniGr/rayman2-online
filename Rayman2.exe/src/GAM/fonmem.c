#include "acp_base.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include "FON/fonmem.h"
#include "FON/FonPub.h"

#include "FON/fonerm.h"
static unsigned long gs_ulFontTextMemorySize;  /* 0x004A7108 */

/* 0x00419300 */
void FON_fn_vFirstInitFONMemory(unsigned long _ulFontTextMemorySize)
{
    Erm_M_InitErrMsg(FON);
    Mmg_M_InitMmg(FON);
    Mmg_fn_cCheckAlignmentValidity();

    Mmg_M_InitSpecificBlock(FON,E_ucFONTextMemoryBlock, _ulFontTextMemorySize, C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);

    gs_ulFontTextMemorySize = _ulFontTextMemorySize;
}

/* 0x00419360 */
void FON_fn_vDesinitFONMemory(void)
{
    Mmg_M_FreeBlock(FON,E_ucFONTextMemoryBlock);
    Mmg_M_DeleteBlock(FON,E_ucFONTextMemoryBlock);
}
