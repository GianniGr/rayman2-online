#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"

#include "MMG/CpaMmg.h"
#include "GAM/STRUCTUR/MemGame.h"
#include "GAM/ErrGame.h"

/* 0x004077A0 */
void __cdecl fn_vFirstInitGameMemory(void)
{
    Mmg_M_InitMmg(Game);
    Mmg_fn_cCheckAlignmentValidity();
}

void fn_vLastDesinitGameMemory(void)
{
}

#include "GAM/ZeMem.h"
#include "ERM/CpaError.h"
#include "GAM/Macros.h"

void GAM_fn_vSetGameMemoryInFix(void)
{
	GAM_g_ucHLMMemoryBlock  = (unsigned char)E_ucGameFixMemory;
}

void GAM_fn_vSetGameMemoryInLevel(void)
{
	GAM_g_ucHLMMemoryBlock  = (unsigned char)E_ucGameLevelMemory;
}

void *fnp_vGameMallocInHLM(unsigned long ulSize)
{
	void *p_vPointer = NULL;

	if (ulSize==0)
	{
		M_GameFatalError(E_uwGameGameMallocBadSize);
	}

	if (GAM_g_ucHLMMemoryBlock>E_ucLastMemoryBlock)
	{
		M_GameFatalError(E_uwGameGameMallocBadBlock);
	}

	Mmg_M_SetModeAlloc4Ch(Game,(unsigned char)GAM_g_ucHLMMemoryBlock,C_ucMmgDefaultChannel);

	if( (p_vPointer = Mmg_fn_p_vAlloc4Ch(ulSize,C_ucMmgDefaultChannel)) == NULL )
		M_GameFatalError(E_uwGameGameMallocAlloc);

	memset(p_vPointer,0,ulSize);

	return (p_vPointer);
}

void __cdecl fn_vGameFreeInHLM(void *p_vPointer)
{
	if (p_vPointer==NULL)
	{
		M_GameInformationError(E_uwGameGameFreeNullPointer);

		return;

	}

	Mmg_M_SetModeAlloc4Ch(Game,(unsigned char)GAM_g_ucHLMMemoryBlock,C_ucMmgDefaultChannel);
	Mmg_fn_vFree4Ch(p_vPointer,C_ucMmgDefaultChannel);
}
#include "TEX.H"
#include "GEO/GeoMem.h"
#include "AI/AI_Proto.h"
#include "SAI/Sai_main.h"

/* 0x00407920 */
void fn_vFreeLevelAllowedMemory(void)
{
unsigned char i;

    GLI_TEX_vKillMemoryChannel(2);
    if (SNA_fn_ucGetLoadType() == 0)
    {
        for (i = E_ucFirstLevelMemoryBlock ; i <= E_ucLastLevelMemoryBlock ; i++)
        {
            Mmg_M_FreeBlock(Game,i);
            Mmg_M_DeleteBlock(Game,i);
        }

        GEO_xDeleteMemoryChannel(ACP_LevelMemoryChannel);
        fn_vFreeAILevelMemory();
        fn_vDeleteAILevelMemory();
        SAI_fn_vDeleteLevelMemory();
    }
    else if (SNA_fn_ucGetLoadType() == 1)
    {
        SAI_fn_vFreeLevelMemory();
    }
    GEO_xSelectMemoryChannel(ACP_FixMemoryChannel);
    AI_fn_vAIUseFixMemory();
    GAM_fn_vSetGameMemoryInFix();
}
