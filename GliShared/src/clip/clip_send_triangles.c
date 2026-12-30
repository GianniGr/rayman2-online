#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"
#include "GEO.h"
#include "GLI.h"

void __cdecl
GLI_DRV_xSendElementTIToClip_TRIANGLES(void *element, GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *ctx;
    unsigned int ctx18;
    GLI_tdstTexture *tex;
    DWORD bitmask;

    GLI_g_pElementBlock = element;
    GLI_SnapshotClipWindow();
    p_stGlobaleMT->lCurrentDrawMask |= 2;
    GLI_g_VertexStride = 10.0f;
    GLI_ResetClipPipeline();

    bitmask = GLI_g_PipelineBitmask;

    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_LoadVertex;
    bitmask |= 0x2u;
    GLI_g_PipelineBitmask = bitmask;

    if ((p_stGlobaleMT->lCurrentDrawMask & 0x400000u) == 0)
        GLI_g_PipelineLabels[GLI_g_PipelineCount] = GLI_PL_LoadColorsFromCtx;
    else
        GLI_g_PipelineLabels[GLI_g_PipelineCount] = GLI_PL_LoadColorsFromElement;
    GLI_g_PipelineCount++;

    ctx = GLI_BIG_GLOBALS;

    if (ctx->xFogIsOn != 0) {
        GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyFog;
        bitmask |= 0x1u;
        GLI_g_PipelineBitmask = bitmask;
    }

    if (ctx->lClippingModeMask & 0x100u) {
        GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_BackfaceCull;
        bitmask |= 0x8u;
        GLI_g_PipelineBitmask = bitmask;
    }

    if ((ctx->lCurrentDrawMask & 0x100000u) == 0) {
        GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CulledVertexCheck;
        bitmask |= 0x10u;
        GLI_g_PipelineBitmask = bitmask;
    }

    ctx18 = ctx->lClippingModeMask;
    {
        unsigned int low_nibble = ctx18 & 0xfu;
        if (low_nibble != 0) {
            if (low_nibble == 0xfu) {

                GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XYGate;
                bitmask |= 0x20u;
                GLI_g_PipelineBitmask = bitmask;
            } else {

                switch (ctx18 & 3u) {
                case 0:
                    break;
                case 1:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XSignCheck;
                    bitmask |= 0x40u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                case 2:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XGateReject;
                    bitmask |= 0x80u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                case 3:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XSignAndGate;
                    bitmask |= 0x100u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                }

                ctx18 = ctx->lClippingModeMask;
                switch (ctx18 & 0xcu) {
                case 0:
                    break;
                case 4:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YGateReject2;
                    bitmask |= 0x200u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                case 8:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YGateReject;
                    bitmask |= 0x400u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                case 0xc:
                    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YSignAndGate;
                    bitmask |= 0x800u;
                    GLI_g_PipelineBitmask = bitmask;
                    break;
                }
            }
        }
    }

    if (ctx->lClippingModeMask & 0x200u) {
        if (ctx->lCurrentDrawMask & 0x100000u) {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_FlagClipComposite;
            bitmask |= 0x1000u;
        } else {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_FlagClip;
            bitmask |= 0x2000u;
        }
        GLI_g_PipelineBitmask = bitmask;
    }

    if (ctx->lClippingModeMask & 0x100u) {
        GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_ZNearClip;
        bitmask |= 0x4000u;
        GLI_g_PipelineBitmask = bitmask;
    }

    if (p_stGlobaleMT->lCurrentDrawMask & 0x400u) {
        unsigned int sel;
        if (p_stGlobaleMT->lHierachDrawMask & 0x2000000u)
            sel = p_stGlobaleMT->lCurrentDrawMask & 0x80000u;
        else
            sel = (~(unsigned long)p_stGlobaleMT->lCurrentDrawMask >> 0x13) & 1u;
        if (sel != 0) {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_BackfaceCullA;
            bitmask |= 0x8000u;
        } else {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_BackfaceCullB;
            bitmask |= 0x10000u;
        }
        GLI_g_PipelineBitmask = bitmask;
    }

    ctx18 = ctx->lClippingModeMask;
    if (ctx18 & 0xf0u) {

        switch (ctx18 & 0x30u) {
        case 0:
            break;
        case 0x20:
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XMaxClip;
            bitmask |= 0x20000u;
            GLI_g_PipelineBitmask = bitmask;
            break;
        case 0x30:

            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XMaxClip;
            bitmask |= 0x20000u;

        case 0x10:
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_XMinClip;
            bitmask |= 0x40000u;
            GLI_g_PipelineBitmask = bitmask;
            break;
        }

        ctx18 = ctx->lClippingModeMask;
        switch (ctx18 & 0xc0u) {
        case 0:
            break;
        case 0x40:
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YMaxClip;
            bitmask |= 0x100000u;
            GLI_g_PipelineBitmask = bitmask;
            break;
        case 0xc0:

            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YMaxClip;
            bitmask |= 0x100000u;

        case 0x80:
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_YMinClip;
            bitmask |= 0x200000u;
            GLI_g_PipelineBitmask = bitmask;
            break;
        }
    }

    tex = p_stGlobaleMT->p_stCurrentTexture;
    if (tex != NULL) {
        if (tex->lIncrementIsEnable != 0) {
            GLI_g_UVScrollU = tex->xAddU;
            GLI_g_UVScrollV = p_stGlobaleMT->p_stCurrentTexture->xAddV;
            if (GLI_g_UVScrollU == 0.0f && GLI_g_UVScrollV == 0.0f) {
                GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyUV;
                bitmask |= 0x2000000u;
                GLI_g_PipelineBitmask = bitmask;
            } else {
                GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyUVOffset;
                bitmask |= 0x1000000u;
                GLI_g_PipelineBitmask = bitmask;
            }
        } else {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_CopyUV;
            bitmask |= 0x2000000u;
            GLI_g_PipelineBitmask = bitmask;
        }

        tex = p_stGlobaleMT->p_stCurrentTexture;
        if (tex->ucCyclingMode & 4u) {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_ScaleU;
        }
        tex = p_stGlobaleMT->p_stCurrentTexture;
        if (tex->ucCyclingMode & 8u) {
            GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PL_ScaleV;
        }
    }

    GLI_AppendTrianglePipelineTerminal();
    GLI_g_PipelineLabels[GLI_g_PipelineCount++] = GLI_PipelineTerminal;
    GLI_ResetStagingCursor();

    GLI_g_pIndexArray    = (short *)((GEO_tdstElementIndexedTriangles *)element)->d_stListOfFacesTripled;
    GLI_g_pAltIndexArray = (short *)((GEO_tdstElementIndexedTriangles *)element)->d_stListOfFacesTripledIndexUV;

    {
        short tri_count = ((GEO_tdstElementIndexedTriangles *)element)->xNbFaces;
        if (tri_count != 0) {
            int n = (int)tri_count;
            do {
                GLI_g_pPipelineCursor = GLI_g_PipelineLabels;
                (*GLI_g_PipelineLabels[0])();
                GLI_g_pIndexArray    = (short *)((unsigned char *)GLI_g_pIndexArray    + 6);
                GLI_g_pAltIndexArray = (short *)((unsigned char *)GLI_g_pAltIndexArray + 6);
            } while (--n != 0);
        }
    }

    GLI_FlushStagedPrimitives();
}
