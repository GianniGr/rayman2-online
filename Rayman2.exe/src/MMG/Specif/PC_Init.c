#include "cpa_std.h"

#include "acp_base.h"
#include "MMG/Specif/PC_Init.h"

#include "acp_opfi.h"

void __cdecl MMG_fn_vInit(int bInitMMG)
{
    /* Copy protection removed: no private import table, no CD drive search. The CD fallback
       paths ("<drive>\\<path>") resolve against the working directory. */
    if (bInitMMG) {
        g_cCDROM = '.';
    }
}
