#include <stdio.h>
#include <string.h>
#include "MMG/Specif/PC_SNAReloc.h"
#include "MMG/Specif/PC_Init.h"
#include "AI.h"
#include "GAM/GamOpt.h"
#include "GAM/ZeMem.h"
#include "GAM/ObjType.h"
#include "GAM/GameEng.h"
#include "GAM/Specif/PC_Session.h"
#include "MGT/Specif/PC_MGT.h"
#include "GAM.h"

#include "MMG/Specif/PC_DscFile.h"
#include "GAM/TextFrmt.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "ERM/CpaError.h"

#include "GAM/Specif/PC_WinMain.h"

#include "SPO.h"

#include "POS.h"
#include "GAM/PlayAnim.h"
#include "SAI/SAI.h"
#include "GLI/Init_Gli.h"
#include "GLI/watrplan.h"
#include "GLI/light.h"
#include "GAM/Specif/Rumble.h"
#include "GLI/Camera.h"
#include "FON/fonfont.h"

#include "AGO/AGO_pub.h"
#include "FIL/FIL_Pub.h"
#include "GAM/Always.h"
#include "SND/sndtype.h"
#include "SND/sndfile.h"
#include "GAM/Clock.h"
#include "PRF.h"

#include "SND/SND.h"

#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "IPT/IPT_Str.h"

#include "GLI.h"

#include "MTH/MTH_fopt.h"
#include "GLI/Specif/PC_Globals.h"
#include "SND/sound3D.h"
#include "SND/sndldbin.h"

#include "GLI/GLI_Defn.h"

#include "GAM/STRUCTUR/Engmode.h"

#include "IPT/IPT_Main.h"
#include "GAM/Micros.h"

#include "GLI/GLD.h"
#include "MOR/MOR.h"
#include "MGT/MGTProto.h"

#include "GEO/GeoMem.h"

#include "INO/INO.h"

#include "GAM/Family.h"
#include "FON/FonPub.h"

#include "GAM/GamSave.h"

#include "GAM/Input.h"

/* 0x0049F374 */
static void fn_vEmptyFunction(void) {}

void (*p_fn_vReadInput)()  = fn_vEngineReadInput;
void (*p_fn_vNetEngine)()  = fn_vEmptyFunction;
void (*p_fn_vEngine)()     = fn_vEmptyFunction;
void (*p_fn_vDisplayAll)() = fn_vEmptyFunction;

/* 0x4046C0 */
unsigned char fn_bEndOfGame(void)
{
	unsigned char ucReturn = 0;

	if (g_stEngineStructure.eEngineMode == EM_ModeStoppingProgram)
		ucReturn = 1;

	return(ucReturn);
}

/* 0x005116ec */
unsigned char fn_bEndOfOneStep(void)
{
    unsigned char ucReturn = 0;

    PRF_fn_vStartChrono( PRF_C_ulFctMainMisc, NULL );

    if (g_stEngineStructure.eEngineMode == EM_ModeStoppingProgram ||
        g_stEngineStructure.eEngineMode == EM_ModeChangeLevel ||
        g_stEngineStructure.eEngineMode == EM_ModePlayerDead ||
        SNA_fn_ucGetLoadType() == 2)
        ucReturn = 1;

    PRF_fn_vStopChrono( PRF_C_ulFctMainMisc, NULL );

    return(ucReturn);
}

void fn_vChooseTheGoodInit(void)
{

    /* 0x402710 */
    switch (g_stEngineStructure.eEngineMode)
    {
    case EM_ModeStartingProgram:
        fn_vFirstInitEngine();          /* 0x00403430 */
        fn_vFreeNextLevelName();
        fn_vChangeEngineMode(EM_ModeEnterGame);

    case EM_ModeEnterGame:

        {
        /* Copy protection removed: every relocation table is read from its first copy in
           LEVELS0.DAT (load key byte 2 = 0); bytes 0 and 1 are set before each load. */
        SNA_g_ucNextRelocationTableToLoad = 0;
        SNA_PC_g_ucNextRelocationTableKind = 0;
        SNA_g_dwNumberOfRelocationTableLoaded = 0;
        GAM_PC_g_ucAlwaysSpawnCounter = 0;

        GAM_fn_vActualizeAllGameViewportSize();
        fn_vInitGameLoop();                      /* 0x004030c0 */
        p_fn_vEngine     = fn_vEngine;       /* 0x0049F37C */
        p_fn_vDisplayAll = fn_vDisplayAll;       /* 0x0049F380 */
        fn_vChangeEngineMode(EM_ModePlaying);
        fn_vValidateAllOption();
        fn_vFreeNextLevelName();
        if (SNA_fn_ucGetLoadType() == 2)
            fn_vChangeEngineMode(EM_ModeStoppingProgram);
        fn_vStartEngineClock();
        return;
        }

    case EM_ModeEnterLevel:
        GAM_fn_vActualizeAllGameViewportSize();
        p_fn_vEngine     = fn_vEngine;       /* 0x0049F37C */
        p_fn_vDisplayAll = fn_vDisplayAll;       /* 0x0049F380 */
        fn_vInitLevelLoop();                     /* 0x403730 */
        fn_vChangeEngineMode(EM_ModePlaying);
        fn_vValidateAllOption();
        return;

    case EM_ModeDeadLoop:
        fn_vInitDeadLoop();             /* 0x00403150 */
        fn_vValidateAllOption();
        fn_vChangeEngineMode(EM_ModePlaying);
        return;

    default:
        M_GameFatalError(E_uwGameChooseTheGoodInitInvalidMode);
        return;
    }
}

/* 0x00404940 */
void fn_vChooseTheGoodDesInit(void)
{
    /* 0x402710 */
    switch (g_stEngineStructure.eEngineMode)
    {
    case EM_ModeStoppingProgram:
        fn_vDesInitLevelLoop();         /* 0x004044a0 */
        fn_vLastDesinitEngine();            /* 0x00403060 */
        return;

    case EM_ModeChangeLevel:

        if (GAM_g_ucSaveGameBeforeChangeLevel != 0)
        {
            fn_bPlayerSaveGameAll();                 /* 0x00410360 */
            fn_bLevelSaveGameAll();                 /* 0x004103a0 */
        }
        else
        {
            GAM_g_ucSaveGameBeforeChangeLevel = 1;
        }
        fn_vDesInitLevelLoop();         /* 0x004044a0 */
        fn_vSetLevelName(fn_p_szGetNextLevelName());
        fn_vChangeEngineMode(EM_ModeEnterLevel);
        return;

    case EM_ModePlayerDead:
        fn_vDesInitDeadLoop();          /* 0x00403280 */
        fn_vChangeEngineMode(EM_ModeDeadLoop);
        return;

    default:
        M_GameFatalError(E_uwGameChooseTheGoodDesinitInvalidMode);
        return;
    }
}

/* 0x004013e0 */
void *fn_hGetDrawSemaphore(void);

GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue);

GLD_tdhViewport fn_hGetGLDViewport(unsigned long _ulValue);

#if defined(RAYMAN2_REGRESS)
#include "app/regress.h"
#endif /* RAYMAN2_REGRESS */

#include "PRF.h"

void fn_vOneTrame(void)
{
    static long   s_lHighFrameRate = 1;
    static unsigned char s_bReadInputDue = 0;   /* the last step's input is not read yet */
    unsigned long ulSteps;

    g_stEngineStructure.hGLDDevice   = (short)fn_hGetGLDDevice(0);
    g_stEngineStructure.hGLDViewport = (short)fn_hGetGLDViewport(0);
    g_stEngineStructure.hDrawSem     = fn_hGetDrawSemaphore();

    p_fn_vNetEngine();
    if (fn_bEndOfGame())
        return;
    /* Fixed logic step: the steps the real time asks for (each one 60 Hz frame: logic, clock,
       input), then one draw, at the display's rate. The last step and the draw are one pass, the
       original frame; with no step due the pass only draws. The steps before the last one draw
       too, hidden (GAM_C_ucEnginePassHidden), so every step is followed by a draw as in the
       original. A step that leaves the playing mode (level change, end) ends the steps, as the
       original leaves its loop after that frame. With the fixed step off, every display frame
       is one original frame (GLI_PC_fn_lGetHighFrameRate). */
    if (GLI_PC_fn_lGetHighFrameRate())
    {
        if (!s_lHighFrameRate)
            GAM_fn_vRestartSteps();
        s_lHighFrameRate = 1;
        ulSteps = GAM_fn_ulComputeStepsToDo();
    }
    else
    {
        s_lHighFrameRate = 0;
        ulSteps = 1;
    }
    /* With the fixed step the input a step ends with is read right before the next step, after
       this frame's window events, not after the step: the draws between two steps would make it
       up to one step old. Still one read per step, in the same order with the steps. */
    if (s_bReadInputDue && ulSteps >= 1)
    {
        s_bReadInputDue = 0;
        p_fn_vReadInput();
    }
    while (ulSteps > 1)
    {
#ifdef RAYMAN2_REGRESS
        REGRESS_fn_vBeforeFrame();
#endif /* RAYMAN2_REGRESS */
        GAM_g_ucEnginePass = GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw | GAM_C_ucEnginePassHidden;
        p_fn_vEngine();
        if (g_stEngineStructure.eEngineMode == EM_ModeStoppingProgram)
        {
            GAM_g_ucEnginePass = GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw;
            return;
        }
        p_fn_vDisplayAll();
        GAM_g_ucEnginePass = GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw;
        p_fn_vReadInput();
        ulSteps = (g_stEngineStructure.eEngineMode == EM_ModePlaying) ? ulSteps - 1 : 0;
    }
    GAM_g_ucEnginePass = (unsigned char)((ulSteps == 1)
                         ? (GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw) : GAM_C_ucEnginePassDraw);
#ifdef RAYMAN2_REGRESS
    if (ulSteps == 1)
        REGRESS_fn_vBeforeFrame();
    else
        REGRESS_fn_vBeforeDraw();
#endif /* RAYMAN2_REGRESS */
    PRF_fn_vStartChrono(PRF_C_ulFctMainLoop, PRF_C_pvMisc);
    p_fn_vEngine();
    if (g_stEngineStructure.eEngineMode == EM_ModeStoppingProgram)
    {
        PRF_fn_vStopChrono(PRF_C_ulFctMainLoop, PRF_C_pvMisc);
        return;
    }
    PRF_fn_vStartChrono(PRF_C_ulFctDisplay, PRF_C_pvRest);
    p_fn_vDisplayAll();
    PRF_fn_vStopChrono(PRF_C_ulFctDisplay, PRF_C_pvRest);
    PRF_fn_vStartChrono(PRF_C_ulFctInput, PRF_C_pvMisc);
    if (GAM_g_ucEnginePass & GAM_C_ucEnginePassStep)
    {
        if (s_lHighFrameRate)
            s_bReadInputDue = 1;    /* read before the next step (above) */
        else
            p_fn_vReadInput();
    }
    PRF_fn_vStopChrono(PRF_C_ulFctInput, PRF_C_pvMisc);
    PRF_fn_vStopChrono(PRF_C_ulFctMainLoop, PRF_C_pvMisc);
    PRF_fn_vComputeAllChrono();
    GAM_g_ucEnginePass = GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw;
    GAM_fn_vSendRumble();   /* once per frame, as the Dreamcast's engine loop */
}
