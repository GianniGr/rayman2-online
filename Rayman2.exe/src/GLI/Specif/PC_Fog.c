#include <string.h>
#include "POS.h"
#include "GLI/util.h"
#include "GLI/light.h"
#include "GLI/Specif/PC_Fog.h"
#include "GLI/light_st.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLI_BigGlobals.h"

tdstFogParams GLI_ga_stFogTable[ GLI_C_lMaxFog ];   /* 0x00503DC0 */
tdstFogParams *GLI_gp_stCurrentFog = GLI_ga_stFogTable;   /* 0x004A0714 */
tdstFogParams *GLI_gp_stLastFog    = GLI_ga_stFogTable + GLI_C_lMaxFog;   /* 0x004A0718 */

char			GLI_cGlobalFogIsOn = 0;

void __cdecl GLI_vSetFog2(GLI_tdxValue xBlendStart, GLI_tdxValue xDepthStart, GLI_tdxValue xBlendEnd,
                          GLI_tdxValue xDepthEnd, GLI_tdxValue xInfinite, GEO_tdstColor *p_stFogColor)
{
    struct tdstFogParams_ *p_stSlot;

#define p_stEntry GLI_gp_stCurrentFog

    if (xDepthEnd < xDepthStart) {
        p_stEntry->xDepthStart = xDepthEnd;
        p_stEntry->xDepthEnd = xDepthStart;
    } else {
        p_stEntry->xDepthStart = xDepthStart;
        p_stEntry->xDepthEnd = xDepthEnd;
    }
    if (xInfinite < p_stEntry->xDepthEnd) {
        p_stEntry->xInfinite = xDepthEnd;
    } else {
        p_stEntry->xInfinite = xInfinite;
    }

    if (xBlendStart < 0.0f) {
        xBlendStart = 0.0f;
    } else if (xBlendStart > 255.0f) {
        xBlendStart = 255.0f;
    }
    if (xBlendEnd < 0.0f) {
        xBlendEnd = 0.0f;
    } else if (xBlendEnd > 255.0f) {
        xBlendEnd = 255.0f;
    }
    p_stEntry->xBlendStart = xBlendStart;
    p_stEntry->xBlendEnd = xBlendEnd;

    p_stEntry->stColor = *p_stFogColor;

    for (p_stSlot = GLI_ga_stFogTable; p_stSlot < p_stEntry; p_stSlot++) {
        if (memcmp(p_stEntry, p_stSlot, sizeof(struct tdstFogParams_)) == 0) {
            GLI_BIG_GLOBALS->p_stActiveFog = p_stSlot;
            return;
        }
    }

    GLI_BIG_GLOBALS->p_stActiveFog = p_stEntry;
    GLI_gp_stCurrentFog = p_stEntry + 1;
    if (GLI_gp_stCurrentFog == GLI_gp_stLastFog) {
        GLI_gp_stCurrentFog = GLI_ga_stFogTable;
    }
#undef p_stEntry
}

/* 0x00424180 */
void __cdecl GLI_vFogOn(void)
{
    GLI_BIG_GLOBALS->xFogIsOn = 1;
}

/* 0x00424190 */
void __cdecl GLI_vFogOff(void)
{
    /* 0x005036ac */
    GLI_BIG_GLOBALS->p_stLastComputedFog = 0;
    /* 0x005036ac */
    GLI_BIG_GLOBALS->p_stActiveFog = 0;
    /* 0x005036ac */
    GLI_BIG_GLOBALS->xFogIsOn = 0;
}
