#include "GLI/Specif/PC_Globals.h"
#include "VIG/Specif/PC_Vignette.h"

/* 0x005010E8 */
GLI_PC_tdstProgressUi g_stDisplayVignetteDuringPlaying;

unsigned char GAM_g_ucRefreshUi;
#include "GLI/Texture.h"
#include "GLI.h"
#include "GLI/send.h"
#include "GLI/ZBuffer.h"
#include "GAM.h"
#include "GAM/DspFix.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/PlayAnim.h"
#include "GAM/ErrGame.h"
#include "GEO/Culling.h"
#include "SPO.h"
#include "SPO/HieDraw.h"
#include "AGO/AGO.h"
#include "GLI/GLD.h"
#include "ERM/CpaError.h"
#include "MOR/MOR.h"
#include "GAM/AlwAct.h"

/* 0x00419A30 */
void fn_vDisplayFix(void)
{
    int bEnabledWrite;

    if (GAM_g_ucRefreshUi)
        GLI_RefreshUiSurfaceUnsynchronized(&g_stDisplayVignetteDuringPlaying);

    GLI_ClearZBufferRegion(g_stEngineStructure.stFixViewportAttr.dwLeftInPixForClip, g_stEngineStructure.stFixViewportAttr.dwRightInPixForClip,
                           g_stEngineStructure.stFixViewportAttr.dwTopInPixForClip, g_stEngineStructure.stFixViewportAttr.dwBottomInPixForClip);

    GLI_xClearViewingList();

    if (GLD_bRequestWriteToViewport(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDFixViewport,
                                    &g_stEngineStructure.stFixViewportAttr, &bEnabledWrite) == 0)
    {
        M_GameFatalError(E_uwGameCantWriteToViewPort);
    }

    GEO_fn_vComputeCameraParametersForCulling(&g_stEngineStructure.stFixViewportAttr, 0.0f);

    HIE_fn_bSendSPOToFixViewport(&g_stEngineStructure.stFixViewportAttr, g_stEngineStructure.ulDisplayMode);
    AGO_vDisplayGAUGES(&g_stEngineStructure.stFixViewportAttr);
    GLI_xSendListToViewport(&g_stEngineStructure.stFixViewportAttr);

    if (GLD_bWriteToViewportFinished(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDFixViewport) == 0)
    {
        M_GameFatalError(E_uwGameCantWriteToViewPortFinished);
    }
}

/* 0x00419B50 */
void fn_vAskToDisplayVignette(char *szName)
{
    if (szName)
    {
        GAM_g_ucRefreshUi = 1;
        VIG_fn_vPreLoadVignetteInStructure(&g_stDisplayVignetteDuringPlaying, szName, 2);
    }
    else
    {
        GAM_g_ucRefreshUi = 0;
        VIG_fn_vFreeVignette(&g_stDisplayVignetteDuringPlaying);
    }
}
