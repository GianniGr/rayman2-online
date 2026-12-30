#include "cpa_std.h"
#include "acp_base.h"
#include "ERM/CpaError.h"

#define __DeclareGlobalVariableErrGEO_h__
#include "GEO/ErrGEO.h"
#undef __DeclareGlobalVariableErrGEO_h__
#define __DeclareGlobalVariableMmgGEO_h__
#include "GEO/MMGGEO.h"
#undef __DeclareGlobalVariableMmgGEO_h__

#include "GEO/GeoMem.h"
#include "MMG/CpaMmg.h"

#include "GLI/Init_Gli.h"
#include "GLI.h"

/* 0x0041BBE0 */
void __cdecl GEO_xInitGEOError(void)
{
    Erm_M_InitErrMsg(GEO);
    Mmg_M_InitMmg(GEO);
    GLI_TEX_vSignalCurrentMemoryChannel(0xff);
    GEO_g_bDynamicAllocation = GEO_C_CanNotUseDynamic;
}

/* 0x0041BC20 */
void GEO_xCreateMemoryChannel(unsigned char ucChannel,unsigned long ulSize)
{
	Mmg_M_InitSpecificBlock(GEO, ucChannel, ulSize, 300000, C_NoAlignement, C_BlockWithFreeFlag);
}

void GEO_xSelectMemoryChannel(unsigned char ucChannel)
{
    if ((E_ucGEOMaxBlocksNb < ucChannel) && (ucChannel != E_ucDynamic))
    {
        Erm_M_ClearLastError ( C_ucErmDefaultChannel );
        Erm_M_UpdateLastError( GEO, C_ucErmDefaultChannel, E_uwGEOUnAvailableChannel , C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, "Malloc allocation");
    }
    g_ucGEOMMemMallocMode = ucChannel;
    GLI_vSignalCurrentMemoryChannel(ucChannel);
}

/* 0x0041BCB0 */
void GEO_xDeleteMemoryChannel(unsigned char ucChannel)
{
    if ((E_ucGEOMaxBlocksNb < ucChannel) && (ucChannel != E_ucDynamic))
    {
        Erm_M_ClearLastError ( C_ucErmDefaultChannel );
        Erm_M_UpdateLastError( GEO, C_ucErmDefaultChannel, E_uwGEOUnAvailableChannel , C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, "Malloc allocation");
    }

    GLI_vKillMemoryChannel(ucChannel);
    Mmg_M_DeleteBlock(GEO, ucChannel);
}
