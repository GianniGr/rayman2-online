#include <stddef.h>
#include <string.h>

#include "SND/SND.h"
#include "SND/Specif/PC_Win32.h"
#include "SND/Specif/PC_SndThrd.h"
#include "SNX/errSnd.h"

#include "SND/snderr.h"

#include "SND/sndmem.h"

#include "MMG/CpaMmg.h"
#define __DeclareGlobalVariableMmgSnd_h__
#include "SNX/mmgsnd.h"

#include "ERM/CpaError.h"
#include "MMG/ErrMmg.h"

void __cdecl SND_fn_vCheckMemory(void)
{
}

#define C_SND_MAINBLOCK_SIZE 100*1024
#define C_SND_MAPBLOCK_SIZE 10*1024

void SND_CALL SND_fn_vInitMallocSnd(void)
{
    Mmg_M_InitMmg(Snd);

    Mmg_M_InitSpecificBlock(Snd,E_ucSndBlockMain,C_SND_MAINBLOCK_SIZE, C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);
    Mmg_M_InitSpecificBlock(Snd,E_ucSndBlockMap,C_SND_MAPBLOCK_SIZE, C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_fn_uwCheckError(g_ucSndModuleId,
                            (unsigned long)SND_fn_ulGetCurrentThreadIdSnd()) != 0) {
        Erm_fn_ClearLastError((unsigned long)SND_fn_ulGetCurrentThreadIdSnd());
        Erm_M_UpdateLastError(Snd, (unsigned long)SND_fn_ulGetCurrentThreadIdSnd(), E_uwSndMemoryBlockError, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, "");
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();
}

void SND_CALL SND_fn_vDesInitMallocSnd(void)
{
    Mmg_M_FreeBlock(Snd,E_ucSndBlockMain);
    Mmg_M_FreeBlock(Snd,E_ucSndBlockMap);
    Mmg_M_DeleteBlock(Snd,E_ucSndBlockMain);
    Mmg_M_DeleteBlock(Snd,E_ucSndBlockMap);
}

void *SND_CALL SND_fn_pvMallocSnd(unsigned long nb_octets)
{
    void          *ptr_temp;
    unsigned char  ucChannel;

    ucChannel = Mmg_fn_ucGiveChannelId(SND_fn_ulGetCurrentThreadIdSnd(), 0);
    Mmg_M_SetModeAlloc4Ch(Snd,E_ucDynamic,ucChannel);
    ptr_temp=Mmg_fn_p_vAlloc4Ch(nb_octets,ucChannel);

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_M_uwCheckError(Mmg,SND_fn_ulGetCurrentThreadIdSnd()))
    {
        SND_PrintUsedStaticMemory();
        Erm_M_ClearLastError(SND_fn_ulGetCurrentThreadIdSnd());
        SND_fn_vDisplayError(E_uwSndMemoryAllocError,"");
        ptr_temp=NULL;
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();

    Mmg_fn_vReleaseChannelId(ucChannel);
    return ptr_temp;
}

void *SND_CALL SND_fn_pvMallocSndEx(unsigned char id_block, unsigned long ulNbBytes)
{
    void* ptr_temp;
    unsigned char ucChannel;

    SND_fn_vCheckMemory();             /* 0x403290 */
    ucChannel = Mmg_fn_ucGiveChannelId(SND_fn_ulGetCurrentThreadIdSnd(), 0);
    Mmg_M_SetModeAlloc4Ch(Snd,id_block,ucChannel );
    ptr_temp=Mmg_fn_p_vAlloc4Ch(ulNbBytes,ucChannel );

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_M_uwCheckError(Mmg,SND_fn_ulGetCurrentThreadIdSnd()))
    {
        SND_fn_vCheckMemory();
        Erm_M_ClearLastError(SND_fn_ulGetCurrentThreadIdSnd());
        SND_fn_vDisplayError(E_uwSndMemoryAllocError,"");
        ptr_temp=NULL;
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();

    Mmg_fn_vReleaseChannelId(ucChannel);
    SND_fn_vCheckMemory();             /* 0x403290 */
    return ptr_temp;
}

void *SND_CALL SND_fn_pvReAllocSndEx(unsigned char id_block, void *pvPtr,
                                      unsigned long ulNbBytes)
{
    void * p_vPtr;
    unsigned char ucChannel;

    SND_fn_vCheckMemory();             /* 0x403290 */
    ucChannel = Mmg_fn_ucGiveChannelId(SND_fn_ulGetCurrentThreadIdSnd(), 0);
    Mmg_M_SetModeAlloc4Ch(Snd,id_block,ucChannel);
    p_vPtr = Mmg_fn_p_vRealloc4Ch(pvPtr,ulNbBytes,ucChannel );

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_M_uwCheckError(Mmg,SND_fn_ulGetCurrentThreadIdSnd()))
    {
        SND_fn_vCheckMemory();
        Erm_M_ClearLastError(SND_fn_ulGetCurrentThreadIdSnd());
        SND_fn_vDisplayError(E_uwSndMemoryAllocError,"");
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();

    Mmg_fn_vReleaseChannelId(ucChannel);
    SND_fn_vCheckMemory();             /* 0x403290 */
    return p_vPtr;
}

void SND_CALL SND_fn_vFreeSnd(void *pvPtr)
{
    unsigned char ucChannel;

    ucChannel = Mmg_fn_ucGiveChannelId(SND_fn_ulGetCurrentThreadIdSnd(), 0);
    Mmg_M_SetModeAlloc4Ch(Snd,E_ucDynamic,ucChannel);
    Mmg_fn_vTestMallocIntegrityAt(pvPtr);  /* 0x403290 */
    Mmg_fn_vFree4Ch(pvPtr,ucChannel);

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_M_uwCheckError(Mmg,SND_fn_ulGetCurrentThreadIdSnd()))
    {
        Erm_M_ClearLastError(SND_fn_ulGetCurrentThreadIdSnd());
        SND_fn_vDisplayError(E_uwSndMemoryAllocError,"");
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();

    Mmg_fn_vReleaseChannelId(ucChannel);
}

void SND_CALL SND_fn_vFreeSndEx(unsigned char id_block, void *pvPtr)
{
    unsigned char ucChannel;

    SND_fn_ulGetCurrentThreadIdSnd();
    SND_fn_vCheckMemory();              /* 0x403290 */
    ucChannel = Mmg_fn_ucGiveChannelId(SND_fn_ulGetCurrentThreadIdSnd(), 0);
    Mmg_M_SetModeAlloc4Ch(Snd,id_block,ucChannel );
    Mmg_fn_vTestMallocIntegrityAt(pvPtr);   /* 0x403290 */
    Mmg_fn_vFree4Ch(pvPtr,ucChannel);

    SND_fn_vEnterCriticalSectionForErrorDisplay();
    if (Erm_M_uwCheckError(Mmg,SND_fn_ulGetCurrentThreadIdSnd()))
    {
        Erm_M_ClearLastError(SND_fn_ulGetCurrentThreadIdSnd());
        SND_fn_vDisplayError(E_uwSndMemoryAllocError,"");
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();

    Mmg_fn_vReleaseChannelId(ucChannel);
    SND_fn_vCheckMemory();              /* 0x403290 */
}

