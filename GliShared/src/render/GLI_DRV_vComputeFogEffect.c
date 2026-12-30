#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GEO.h"

/* 0x10008c50 */
void __cdecl GLI_DRV_vComputeFogEffect(GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    GLI_tdstAligned3DVector *vertex;
    GLI_tdstAligned3DVector *end;
    DWORD *output;
    union { float f; DWORD ul; } uFog;

    if (GLI_BIG_GLOBALS->xFogIsOn == 0)
        return;

    if (GLI_BIG_GLOBALS->p_stLastComputedFog != GLI_BIG_GLOBALS->p_stActiveFog) {
        GLI_UpdateFogParameters((float *)GLI_BIG_GLOBALS->p_stActiveFog);
        GLI_BIG_GLOBALS->p_stLastComputedFog = GLI_BIG_GLOBALS->p_stActiveFog;
    }

    vertex = p_stGlobaleMT->GLI_TurnedScaledDisplecedPoint;
    end = vertex + ((GEO_tdstGeometricObject *)p_stGlobaleMT->p_stObj)->xNbPoints;
    output = (DWORD *)p_stGlobaleMT->GLI_aDEF_stColorsRLIS;
    for (; vertex < end; vertex++, output++) {
        if (vertex->xZ >= GLI_g_FogEnd)
            *output = GLI_g_FogAlphaFar;
        else if (vertex->xZ <= GLI_g_FogOffset)
            *output = 0xff000000u;
        else {
            uFog.f = 1.0f - (vertex->xZ - GLI_g_FogOffset) * GLI_g_FogSlope
                     - -49152.0f;
            if (uFog.ul & 0x0000ff00u)
                *output = 0xff000000u;
            else
                *output = uFog.ul << 24;
        }
    }
}
