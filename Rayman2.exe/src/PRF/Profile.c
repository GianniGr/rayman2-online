/*=========================================================================
 * Profile.c : profiler chronos (original engine structure: PRF module), USE_PROFILER only
 *
 * The original measures each slot with the internal timer and averages over frames for its
 * on-screen raster. The fork sends the same chronos to the Tracy profiler (client library
 * TracyClient, CMake R2_PROFILER): a chrono is a zone named after its slot, with the user data as
 * the zone's value; PRF_fn_vComputeAllChrono is the frame mark. Chronos of one slot may nest
 * (a recursion): each slot keeps a small stack of open zones.
 *=========================================================================*/

#include "PRF.h"
#include "tracy/TracyC.h"

#define PRF_C_lMaxNbNested          8

/* chronos run in the engine thread and in the sound thread: each thread its own open zones */
#if defined(_MSC_VER)
#define PRF_M_THREAD                __declspec(thread)
#else
#define PRF_M_THREAD                __thread
#endif /* _MSC_VER */
#define PRF_C_lMaxNbIndependantVariable 16

static char *PRF_g_a_szFunctionName[PRF_C_lMaxNbFunction] =
{
    "MainLoop", "Display", "AI", "Collisions", "CollisionsChar", "DNM", "AnimPlayer", "Input",
    "Editor", "Sound", "Flip", "MainMisc", "IADNMPLAMisc", "HIE", "WaitFor3dFx",
    "DisplaySpecific", "DisplayCommon", "DisplaySprite", "MicroInput",
    "GLI2", "GLI3", "GLI4", "GLI5", "GLI6", "GLI7", "GLI8",
    /* the fork's */
    "Logic", "SendSector", "SendToViewport", "DisplayFix", "EndScene", "Camera", "Particles",
    "GeoDraw", "DrvDraw", "DrvTexture", "SoundMix", "Light", "FrameWait", "Load", "DrvClip",
    "DrvState", "StaticWorld", "Characters", "Shadow", "AGO", "BlendAnim"
};

static struct ___tracy_source_location_data PRF_g_a_stSourceLocation[PRF_C_lMaxNbFunction];
static PRF_M_THREAD TracyCZoneCtx PRF_g_a_a_stOpenZone[PRF_C_lMaxNbFunction][PRF_C_lMaxNbNested];
static PRF_M_THREAD long PRF_g_a_lNbOpen[PRF_C_lMaxNbFunction];
static char         *PRF_g_a_szIndependantVariableName[PRF_C_lMaxNbIndependantVariable];
static int           PRF_g_bModuleInitialized = 0;

/* one color per module family, so the timeline reads at a glance */
static unsigned long PRF_fn_ulColorOfFunction(unsigned long _ulFunctionNumber)
{
    switch (_ulFunctionNumber)
    {
    case PRF_C_ulFctAI:            return 0x3060c0;
    case PRF_C_ulFctDNM:
    case PRF_C_ulFctCollisions:
    case PRF_C_ulFctCollisionsChar: return 0xc08030;
    case PRF_C_ulFctAnimPlayer:
    case PRF_C_ulFctBlendAnim:     return 0x30a060;
    case PRF_C_ulFctSound:
    case PRF_C_ulFctSoundMix:      return 0x9050a0;
    case PRF_C_ulFctFlip:
    case PRF_C_ulFctFrameWait:     return 0x606060;
    default:
        if (_ulFunctionNumber >= PRF_C_ulFctGeoDraw && _ulFunctionNumber <= PRF_C_ulFctDrvState)
            return 0xc04040;
        return 0;
    }
}

void PRF_fn_vInitProfileModule(void)
{
    unsigned long i;

    if (PRF_g_bModuleInitialized)
        return;
    for (i = 0; i < PRF_C_lMaxNbFunction; i++)
    {
        PRF_g_a_stSourceLocation[i].name     = PRF_g_a_szFunctionName[i];
        PRF_g_a_stSourceLocation[i].function = PRF_g_a_szFunctionName[i] ? PRF_g_a_szFunctionName[i] : "PRF";
        PRF_g_a_stSourceLocation[i].file     = __FILE__;
        PRF_g_a_stSourceLocation[i].line     = i;
        PRF_g_a_stSourceLocation[i].color    = PRF_fn_ulColorOfFunction(i);
    }
    PRF_g_bModuleInitialized = 1;
}

void PRF_fn_vDesInitProfileModule(void)
{
    PRF_g_bModuleInitialized = 0;
}

void PRF_fn_vStartChrono(unsigned long _ulFunctionNumber, void *p_vUserData)
{
    TracyCZoneCtx stZone;

    if (!PRF_g_bModuleInitialized)
        PRF_fn_vInitProfileModule();
    if (_ulFunctionNumber >= PRF_C_lMaxNbFunction)
        return;
    stZone = ___tracy_emit_zone_begin(&PRF_g_a_stSourceLocation[_ulFunctionNumber], 1);
    if (p_vUserData)
        ___tracy_emit_zone_value(stZone, (unsigned long)p_vUserData);
    if (PRF_g_a_lNbOpen[_ulFunctionNumber] < PRF_C_lMaxNbNested)
        PRF_g_a_a_stOpenZone[_ulFunctionNumber][PRF_g_a_lNbOpen[_ulFunctionNumber]] = stZone;
    PRF_g_a_lNbOpen[_ulFunctionNumber]++;
}

void PRF_fn_vStopChrono(unsigned long _ulFunctionNumber, void *p_vUserData)
{
    long lIndex;

    (void)p_vUserData;
    if (_ulFunctionNumber >= PRF_C_lMaxNbFunction || PRF_g_a_lNbOpen[_ulFunctionNumber] <= 0)
        return;
    lIndex = --PRF_g_a_lNbOpen[_ulFunctionNumber];
    if (lIndex < PRF_C_lMaxNbNested)
        ___tracy_emit_zone_end(PRF_g_a_a_stOpenZone[_ulFunctionNumber][lIndex]);
}

void PRF_fn_vComputeAllChrono(void)
{
    ___tracy_emit_frame_mark(0);
}

void PRF_fn_vSetIndependantVariableName(unsigned long i, char *_szName)
{
    if (i < PRF_C_lMaxNbIndependantVariable)
        PRF_g_a_szIndependantVariableName[i] = _szName;
}

void PRF_fn_vSetIndependantVariable(unsigned long i, long lValue)
{
    if (i < PRF_C_lMaxNbIndependantVariable && PRF_g_a_szIndependantVariableName[i])
        ___tracy_emit_plot(PRF_g_a_szIndependantVariableName[i], (double)lValue);
}
