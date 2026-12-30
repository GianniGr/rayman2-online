#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"

void __cdecl
GLI_DRV_vClearZBufferRegion(long x0, long x1, long y0, long y1)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *globals = GLI_BIG_GLOBALS;

    (void)x0;
    (void)x1;
    (void)y0;
    (void)y1;

    if (globals->bDrawMirrorSymetric == 0) {
        GLI_g_p_stDevice->vClearDevice(1, 0, 0);
        GLI_SetBeginSceneOpaqueTextureState();
    }
}
