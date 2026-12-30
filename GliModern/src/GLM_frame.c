/*
 ----------------------------------------------------------------------------------------
  GLM_frame.c : the modern renderer's frame (docs/PLAN.md "The frame"): the marks around
  the world, and the scene into the driver's target.
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "GliModern/GliModern.h"
#include "GLI/GLD.h"

#include <SDL3/SDL.h>

#define C_ulTurnFrames  20ul    /* R2_MODERN=2 */

static long GLM_gs_lAsked = -2;            /* R2_MODERN: 0 off, 1 on, 2 in turns with the original (for measuring), -1 not set: the setting; -2: not read yet */
static unsigned long GLM_gs_ulNbWorlds = 0;
static long GLM_gs_bInWorld = 0;
static struct GLD_tdstViewportAttributes_ *GLM_gs_p_stVpt = NULL;    /* during the hand-over */

long GLM_fn_bIsOn(void)
{
    if ( GLM_gs_lAsked == -2 )
    {
        const char *szValue = SDL_getenv("R2_MODERN");

        GLM_gs_lAsked = szValue == NULL ? -1 : szValue[0] == '1' ? 1 : szValue[0] == '2' ? 2 : 0;
    }
    /* the limit is 0 without the Vulkan driver, on a device that lacks something and after a failure: the original's draws */
    return GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityModern) > 0
           && (GLM_gs_lAsked == -1 ? GLD_PC_lGetQuality(GLD_PC_C_lQualityModern) : GLM_gs_lAsked) != 0;
}

/* the device closes, idle: everything made on it goes */
static void GLM_fn_vClose(void)
{
    GLM_fn_vCloseScene();
    GLM_gs_bInWorld = 0;
}

static long GLM_fn_bDrawWorld(const GLI_tdstVKHandOver *p_stFrame)
{
    return GLM_fn_bDrawScene(p_stFrame, GLM_gs_p_stVpt);
}

void GLM_fn_vLevelLoaded(void)
{
    GLI_tdstVKHandOver stFrame;

    if ( GLM_fn_bIsOn() && GLI_VK_fn_bGetTarget(&stFrame) )
    {
        GLI_g_p_fn_vVKModernClose = GLM_fn_vClose;
        GLM_fn_bMakeScene(&stFrame);
    }
}

void GLM_fn_vBeginWorld(void)
{
    if ( !GLM_fn_bIsOn() )
    {
        return;
    }
    if ( GLM_gs_lAsked == 2 && ((GLM_gs_ulNbWorlds++ / C_ulTurnFrames) & 1) == 0 )
    {
        return;
    }
    GLI_g_p_fn_vVKModernClose = GLM_fn_vClose;
    GLM_gs_bInWorld = 1;
    GLI_VK_fn_vWithholdDraws(1);
}

/* what is behind all of the world and moves with nothing: the driver draws it, before the hand-over */
void GLM_fn_vSetDriverDraws(long bOn)
{
    if ( GLM_gs_bInWorld )
    {
        GLI_VK_fn_vWithholdDraws(!bOn);
    }
}

void GLM_fn_vEndWorld(struct GLD_tdstViewportAttributes_ *_p_stVpt, long bShown)
{
    float a4_xClipWindow[4];

    if ( !GLM_gs_bInWorld )
    {
        return;
    }
    GLM_gs_bInWorld = 0;
    GLI_VK_fn_vWithholdDraws(0);
    if ( bShown )
    {
        a4_xClipWindow[0] = (float)_p_stVpt->dwClipLeftInPix;
        a4_xClipWindow[1] = (float)_p_stVpt->dwClipRightInPix;
        a4_xClipWindow[2] = (float)_p_stVpt->dwClipTopInPix;
        a4_xClipWindow[3] = (float)_p_stVpt->dwClipBottomInPix;
        GLM_gs_p_stVpt = _p_stVpt;
        GLI_VK_fn_vHandOver(a4_xClipWindow, GLM_fn_bDrawWorld);
    }
}
