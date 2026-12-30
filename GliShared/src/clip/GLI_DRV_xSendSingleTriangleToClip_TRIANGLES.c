#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"
#include "GEO.h"
#include "GLI.h"

/* FIX(BUGS.md#35) */
void __cdecl
GLI_DRV_xSendSingleTriangleToClip_TRIANGLES(void *pVertices, void *pUVSrc, GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    const unsigned int *src = (const unsigned int *)pVertices;
    short               indices[3];

    indices[0] = 0;
    indices[1] = 1;
    indices[2] = 2;

    p_stGlobaleMT->lCurrentDrawMask |= 2;

    GLI_ResetClipPipeline();

    if (GLI_BIG_GLOBALS->xFogIsOn != 0) {
        GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyFog;
    }
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_BackfaceCull;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XYGate;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_ZNearClip;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XMaxClip;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XMinClip;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YMinClip;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YMaxClip;
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyUV;

    GLI_AppendTrianglePipelineTerminal();
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PipelineTerminal;

    GLI_ResetStagingCursor();

    *(unsigned int *)(GLI_g_pStagingCursor + 0x00) = src[0];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x04) = src[1];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x0c) = src[2];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x08) = *(unsigned int *)(GLI_g_pStagingCursor + 0x0c);
    *(unsigned int *)(GLI_g_pStagingCursor + 0x20) = src[4];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x24) = src[5];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x2c) = src[6];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x28) = *(unsigned int *)(GLI_g_pStagingCursor + 0x2c);
    *(unsigned int *)(GLI_g_pStagingCursor + 0x40) = src[8];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x44) = src[9];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x4c) = src[10];
    *(unsigned int *)(GLI_g_pStagingCursor + 0x48) = *(unsigned int *)(GLI_g_pStagingCursor + 0x4c);
    *(unsigned int *)(GLI_g_pStagingCursor + 0x10) = 0xffffffffu;
    *(unsigned int *)(GLI_g_pStagingCursor + 0x30) = 0xffffffffu;
    *(unsigned int *)(GLI_g_pStagingCursor + 0x50) = 0xffffffffu;

    GLI_g_pUVSrc[0]       = (float *)pUVSrc;
    GLI_g_pUVSrc[1]       = (float *)((unsigned char *)pUVSrc + 8);
    GLI_g_pUVSrc[2]       = (float *)((unsigned char *)pUVSrc + 0x10);
    GLI_g_pIndexArray     = indices;
    GLI_g_pPipelineCursor = GLI_g_PipelineLabels;

    (*GLI_g_PipelineLabels[0])();
    GLI_FlushStagedPrimitives();
}
