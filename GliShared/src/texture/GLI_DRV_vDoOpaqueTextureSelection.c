#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/GLI_DX6Constants.h"
#include "GLI.h"

static __inline void GLI_SetAlphaTestMode(unsigned char mode)
{
    if (GLI_g_TextureStageColorOp != mode) {
        if (GLI_g_TextureStageColorOp == 2) {
            GLI_SetBeginSceneOpaqueTextureState();
        }
        GLI_DRV_M_SetRenderState(GLI_D3DRS_ALPHATESTENABLE, mode == 5);
        GLI_g_TextureStageColorOp = mode;
    }
}

static __inline void GLI_SetModulatedAlphaState(void)
{
    GLI_DRV_M_SetRenderState(GLI_D3DRS_ALPHATESTENABLE, 0);
    GLI_DRV_M_SetRenderState(GLI_D3DRS_ALPHABLENDENABLE, 1);
    GLI_DRV_M_SetRenderState(GLI_D3DRS_SRCBLEND, GLI_D3DBLEND_SRCALPHA);
    GLI_DRV_M_SetRenderState(GLI_D3DRS_DESTBLEND, GLI_D3DBLEND_INVSRCALPHA);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLOROP, GLI_D3DTOP_MODULATE);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLORARG1, GLI_D3DTA_TEXTURE);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_COLORARG2, GLI_D3DTA_DIFFUSE);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAOP, GLI_D3DTOP_MODULATE);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG1, GLI_D3DTA_TEXTURE);
    GLI_DRV_M_SetTextureStageState(0, GLI_D3DTSS_ALPHAARG2, GLI_D3DTA_DIFFUSE);
    GLI_g_TextureStageColorOp = 2;
}

#define M_Big GLI_BIG_GLOBALS
#define M_Texture (elem->p_stCurrentTexture)

void __cdecl GLI_DRV_vDoOpaqueTextureSelection(GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *elem;
    int hasTexture;
    unsigned char ucAddressMode;

    elem = p_stGlobaleMT;
    if (M_Texture != NULL && M_Texture->bIsAvailable != 0) {
        hasTexture = 1;
    } else {
        hasTexture = 0;
    }

    elem->xTextureDontAcceptFog = 0;

    if (M_Big->lAMirrorIsDetected != 0) {
        M_Big->lAMirrorIsDetected = 3;
    }
    if ((M_Big->lAMirrorIsDetected == 0 && hasTexture &&
         (M_Texture->ulTextureCaps & (GLI_C_Tex_lAlphaTexture | GLI_C_Tex_lNZFilteredTexture | GLI_C_Tex_lAddTransparencyTexture))) ||
        (!(elem->lCurrentDrawMask & 8) && elem->xGlobalAlpha < 0.98f)) {
        elem->lClippingModeMask |= 0x8000;
        if (hasTexture && !(M_Texture->ulTextureCaps & GLI_C_Tex_lAlphaTexture)) {
            elem->xTextureDontAcceptFog = 1;
        }
        return;
    }

    elem->lClippingModeMask &= 0xffff7fff;

    if (elem->lCurrentDrawMask & 0x40000000) {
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

    if (elem->lCurrentDrawMask & 0x08000000) {
        GLI_EnsureZWriteEnabled();
    } else {
        GLI_DisableZWriteIfEnabled();
    }

    if (hasTexture) {
        if (M_Texture->ulTextureCaps & GLI_C_Tex_lAlphaTest) {
            GLI_SetAlphaTestMode(5);
        } else if (M_Big->lAMirrorIsDetected & 2) {
            GLI_SetModulatedAlphaState();
        } else {
            GLI_SetAlphaTestMode(4);
        }

        if (M_Texture->ulTextureCaps & GLI_C_Tex_lNZTexture) {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_COLORKEYENABLE, 1);
        } else {
            GLI_DRV_M_SetRenderState(GLI_D3DRS_COLORKEYENABLE, 0);
        }

        ucAddressMode = (unsigned char)(M_Texture->ucCyclingMode & 3);
        if (ucAddressMode != GLI_g_TextureAddressMode) {
            GLI_g_TextureAddressMode = ucAddressMode;
            switch (ucAddressMode) {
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
        GLI_SetAlphaTestMode(4);
        GLI_DRV_M_SetTexture(0, NULL);
    }
}

#undef M_Texture
#undef M_Big
