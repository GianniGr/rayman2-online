#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"
#include "GliDX6vf/GLI_DX6Constants.h"
#include "GLI.h"

#define CTX_DRAW_MASK_ZTEST_BIT     0x40000000u

void GLI_ApplyViewingListInitialRenderState(void)
{
    GLI_DisableZWriteIfEnabled();
    GLI_DRV_M_SetRenderState(GLI_D3DRS_ALPHATESTENABLE, 0);
    GLI_DRV_M_SetRenderState(GLI_D3DRS_ALPHABLENDENABLE, 1);
    GLI_DRV_M_SetRenderState(GLI_D3DRS_SRCBLEND, GLI_D3DBLEND_SRCALPHA);
}

#define GLI_CTXP ctx

#define M_Big GLI_BIG_GLOBALS
#define M_Texture (GLI_CTXP->p_stCurrentTexture)

void GLI_ApplyViewingListNodeRenderState(GLI_tdstInternalGlobalValuesFor3dEngine *ctx)
{
    unsigned char ucCyclingMode;

    if (GLI_CTXP->lCurrentDrawMask & CTX_DRAW_MASK_ZTEST_BIT) {
        GLI_EnsureZFuncGreaterequal();
    } else {
        GLI_EnsureZFuncAlways();
    }

    if (M_Big->xFogIsOn) {
        if (M_Big->p_stLastComputedFog != M_Big->p_stActiveFog) {
            GLI_UpdateFogParameters((float *)M_Big->p_stActiveFog);
            M_Big->p_stLastComputedFog = M_Big->p_stActiveFog;
        }
        if (GLI_g_FogEnableState == 0) {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_FOGENABLE, 1);
            GLI_g_FogEnableState = 1;
        }
    } else {
        if (GLI_g_FogEnableState != 0) {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_FOGENABLE, 0);
            GLI_g_FogEnableState = 0;
        }
    }

    if (M_Texture != NULL && M_Texture->bIsAvailable != 0) {
        if (M_Texture->ulTextureCaps & GLI_C_Tex_lAddTransparencyTexture) {

            if (GLI_g_TextureStageColorOp != 1) {
                GLI_DRV_M_SetRenderState(GLI_D3DRS_DESTBLEND, GLI_D3DBLEND_ONE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLOROP, GLI_D3DTOP_SELECTARG1);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLORARG1, GLI_D3DTA_TEXTURE);
                /* FIX(BUGS.md#17): the source alpha is the texture's times the vertex's, as the
                   Glide driver combines it, so a fading or dimmed additive texture shows */
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAOP, GLI_D3DTOP_MODULATE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG1, GLI_D3DTA_TEXTURE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG2, GLI_D3DTA_DIFFUSE);
                GLI_g_TextureStageColorOp = 1;
            }
            if (GLI_g_FogEnableState != 0) {
                GLI_DRV_M_SetRenderState(GLI_D3DRS_FOGENABLE, 0);
                GLI_g_FogEnableState = 0;
            }
        } else {

            if (GLI_g_TextureStageColorOp != 2) {
                GLI_DRV_M_SetRenderState(GLI_D3DRS_DESTBLEND, GLI_D3DBLEND_INVSRCALPHA);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLOROP, GLI_D3DTOP_MODULATE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLORARG1, GLI_D3DTA_TEXTURE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLORARG2, GLI_D3DTA_DIFFUSE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAOP, GLI_D3DTOP_MODULATE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG1, GLI_D3DTA_TEXTURE);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG2, GLI_D3DTA_DIFFUSE);
                GLI_g_TextureStageColorOp = 2;
            }
        }

        if (M_Texture->ulTextureCaps & GLI_C_Tex_lNZTexture) {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_COLORKEYENABLE, 1);
        } else {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_COLORKEYENABLE, 0);
        }

        ucCyclingMode = (unsigned char)(M_Texture->ucCyclingMode & 3);
        if (ucCyclingMode != GLI_g_TextureAddressMode) {
            GLI_g_TextureAddressMode = ucCyclingMode;
            switch (ucCyclingMode) {
            case 0:
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSU, GLI_D3DTADDRESS_CLAMP);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSV, GLI_D3DTADDRESS_CLAMP);
                break;
            case 1:
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSU, GLI_D3DTADDRESS_CLAMP);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSV, GLI_D3DTADDRESS_WRAP);
                break;
            case 2:
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSU, GLI_D3DTADDRESS_WRAP);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSV, GLI_D3DTADDRESS_CLAMP);
                break;
            case 3:
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSU, GLI_D3DTADDRESS_WRAP);
                GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ADDRESSV, GLI_D3DTADDRESS_WRAP);
                break;
            }
        }

        GLI_DRV_M_SetTexture(0, M_Texture->p_stSpecParam);
    } else {

        if (GLI_g_TextureStageColorOp == 1) {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_DESTBLEND, GLI_D3DBLEND_INVSRCALPHA);
        }
        GLI_DRV_M_SetTexture(0, NULL);
        GLI_g_TextureStageColorOp = 0;
    }
}

#undef M_Texture
#undef M_Big
#undef GLI_CTXP
