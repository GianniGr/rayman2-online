#include "AI.h"
#include "AI/Specif/PC_Procedur.h"

#include <stdlib.h>

/* 0x004137A0 */
void __cdecl fnInvertPad(void)
{
    AI_PAD_lCurXValue = -AI_PAD_lCurXValue;
    AI_PAD_lCurYValue = -AI_PAD_lCurYValue;
}

/* 0x004137C0 */
void __cdecl fnRandomPad(void)
{
    float Test;

    Test = (float) (rand() *2);
    Test /= (float) RAND_MAX;
    AI_PAD_lCurXValue *= Test;
    AI_PAD_lCurYValue *= Test;
}
#include "TMR/TMR.h"
#include "GAM.h"
#include "GAM/PlayAnim.h"

/* 0x00413800 */
void fnIncDeltaTime(void)
{
	stTimerCount stRealTimeCountTmp;
	unsigned long ulDeltaTime;

		fn_wTimerRead(g_stEngineStructure.stEngineTimer.sTimerHandle,&stRealTimeCountTmp);

		if ( stRealTimeCountTmp.m_ulHighPart == g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart )
		{
			ulDeltaTime = stRealTimeCountTmp.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
		}
		else
		{
			if ( stRealTimeCountTmp.m_ulLowPart >= g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart )
				ulDeltaTime = stRealTimeCountTmp.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
			else
			{
				ulDeltaTime = stRealTimeCountTmp.m_ulLowPart + (0xffffffff - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart + 1);
			}
		}

		if ( g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart >= ulDeltaTime )
				g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart -= ulDeltaTime;
		else
		{
				g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart -= ulDeltaTime;

				g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart--;
		}
}
#include "IPT/IPT.h"
#include "GAM/PlayAnim/PlayEvts.h"
#include "GAM/PlayAnim/Specif/PC_Playevts.h"
#include "GAM/STRUCTUR/Input_s.h"

/* 0x00413860 */
void __cdecl fn_vAnalyse3DOSSpecialInputActions(void)
{
    unsigned char bSnapShot = (IPT_fn_bIsJustValidated(g_st_3DOS_EntryActions.hScreenSnapShot) == IPT_C_TRUE);

    if (bSnapShot)
    {
        fn_vSaveEngineClock();
        fn_vGetAndSaveSnapShotOfScreenAsBMP();
        fn_vLoadEngineClock();
    }
}
#include "GAM/STRUCTUR/Engmode.h"
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#include "GAM/Specif/DCInput.h"
#endif /* RAYMAN2_DREAMCAST_LEVELS */
#include "GAM/Input.h"

void __cdecl fn_vEngineReadInput(void)
{
	if (g_stEngineStructure.eInputMode==IM_Normal)
	{
		IPT_fn_vReadInput();
#ifdef RAYMAN2_DREAMCAST_LEVELS
		fn_vDCInputKeysToAxes();
#endif /* RAYMAN2_DREAMCAST_LEVELS */
		fn_vAnalyse3DOSSpecialInputActions();

	}
}

#define				PRF_C_lMaxNbCheatCodeVariable 4
#define				CHEAT_CODE0	0
#define				CHEAT_CODE_DELTA_TIME	1
#define				CHEAT_CODE_INVERT_PAD	2
#define				CHEAT_CODE_RANDOM_PAD 3

/* 0x004A7080 */
BOOL				a_lCheatCodeVariable[PRF_C_lMaxNbCheatCodeVariable] = {FALSE, FALSE, FALSE, FALSE};
void				(*a_p_fnCheatCodeFonction[PRF_C_lMaxNbCheatCodeVariable] )(void)= {NULL, fnIncDeltaTime, fnInvertPad, fnRandomPad};
