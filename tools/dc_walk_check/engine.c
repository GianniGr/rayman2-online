/* Dreamcast walk check (tools/dc_walk_check.py): the engine's memory calls that
   GAM/Specif/DCLoad.c uses, on the C runtime, so the check links without the engine. Every
   allocation of the Dreamcast data is the game module's dynamic memory, which on the PC is the
   C runtime's heap as well. The files are read with the level data files' calls of
   MMG/SNA_pc.h (MMG/SNA_file.c). */
#include <stdlib.h>

#include "SND/snddef.h"     /* the platform's headers, as in the engine */
#include "MMG/Specif/PC_CpaMmg.h"

unsigned char g_ucGameModuleId;

void __cdecl Mmg_fn_v_SetModeAlloc(uint8_t ucModuleId, uint8_t ucNewMode, unsigned char ucChannel)
{
    (void)ucModuleId; (void)ucNewMode; (void)ucChannel;
}

void *__cdecl fn_p_vGenAlloc(uint32_t ulSize, uint32_t ulHeapId)
{
    (void)ulHeapId;
    return malloc(ulSize);
}

void __cdecl fn_vGenFree(void *pUser, uint32_t ulHeapId)
{
    (void)ulHeapId;
    free(pUser);
}
