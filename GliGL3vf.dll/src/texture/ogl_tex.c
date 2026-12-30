/*
 ----------------------------------------------------------------------------------------
  ogl_tex.c : textures of the OpenGL 3.3 driver: the engine's textures into GL objects,
  their texels packed and widened as tex_convert.c does it (format choice, colour key).
 ----------------------------------------------------------------------------------------
 */
#include "GliGL3vf/GliGL3vf.h"
#include "PRF.h"
#include "GLI.h"
#include "GliDX6vf/GLI_TexConvert.h"

#include <stdlib.h>
#include <string.h>

/*
 ----------------------------------------------------------------------------------------
  Description : every texture the engine has read, into GL (Direct3D 6: a surface per
                texture in the selected format, its mip levels, then Load into the device)
 ----------------------------------------------------------------------------------------
 */
void __cdecl
GLI_GL3_DRV_vDownLoadTextures(long bRestore, long lTextureMode, int bReloading)
{
    tdstGliCaps *p_stCaps = &GLI_g_stCaps;
    unsigned long ulProgressStep = (unsigned long)GLI_gs_lNumberOfTextureToCreate / 10;
    unsigned long ulProgressNext = ulProgressStep;
    long bUseMipMap = (p_stCaps->ulTextureCaps & E_TEX_SupportMipMap) != 0;
    long lSlot;

    (void)bRestore;
    (void)lTextureMode;     /* where the Direct3D 6 driver puts its surfaces */

    GLI_fn_vFlushDraws(1);  /* the loads below bind textures */
    PRF_fn_vStartChrono(PRF_C_ulFctDrvTexture, PRF_C_pvMisc);

    for ( lSlot = 0 ; lSlot < C_lNbSlots ; lSlot++ )
    {
        unsigned char *p_ucTexture;
        GLI_tdstGLTexture *p_stGLTexture;
        tdstPixelFormat stFormat;
        unsigned int *d_ulPixels;
        long lWidth, lHeight, lLevels, lLevel;
        unsigned char *p_ucColorTable = NULL;

        if ( GLI_gs_aDEFTableOfTextureMemoryChannels[lSlot] == C_ulSlotEmpty )
        {
            continue;
        }
        p_ucTexture = (unsigned char *)GLI_gs_aDEFTableOfTextureAlreadyRead[lSlot];
        if ( p_ucTexture == NULL )
        {
            continue;
        }

        GLI_xLoadTextureInTexelField((struct GLI_tdstTexture_ *)p_ucTexture, GLI_gs_p_ConvertBufferMipMapping, bReloading);

        GLI_vSelectPixelFormatForTexture(M_TexUL(p_ucTexture, C_lTexCaps), &stFormat);
        lWidth = M_TexUW(p_ucTexture, C_lTexWidth);
        lHeight = M_TexUW(p_ucTexture, C_lTexHeight);
        lLevels = (bUseMipMap && *(long *)(p_ucTexture + C_lTexNbLod) != 0)
                  ? *(long *)(p_ucTexture + C_lTexNbLod) : 0;
        if ( M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexPaletteTexture )
        {
            p_ucColorTable = *(unsigned char **)(p_ucTexture + C_lTexColorTable);
        }

        d_ulPixels = (unsigned int *)malloc((size_t)lWidth * (size_t)lHeight * 4);
        p_stGLTexture = (GLI_tdstGLTexture *)malloc(sizeof(GLI_tdstGLTexture));
        if ( d_ulPixels == NULL || p_stGLTexture == NULL )
        {
            free(d_ulPixels);
            free(p_stGLTexture);
            GLI_vTextureLoadError(p_ucTexture, 0, "Create surface failed");
            continue;
        }
        memset(p_stGLTexture, 0, sizeof(*p_stGLTexture));
        p_stGLTexture->bAlphaFormat = stFormat.ulAMask != 0;
        p_stGLTexture->bColorKey = (M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexNZTexture) != 0;
        p_stGLTexture->bMipMaps = lLevels != 0;
        p_stGLTexture->lAddressMode = -1;

        GLI_g_stGL.p_fn_GenTextures(1, &p_stGLTexture->uiName);
        GLI_g_stGL.p_fn_BindTexture(GL_TEXTURE_2D, p_stGLTexture->uiName);
        GLI_g_stGL.p_fn_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        GLI_g_stGL.p_fn_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                                      lLevels != 0 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        GLI_g_stGL.p_fn_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, lLevels);

        GLI_fn_vConvertTextureLevel(*(unsigned int **)(p_ucTexture + C_lTexBitmap), d_ulPixels, lWidth,
                                    lHeight, &stFormat, p_ucTexture);
        GLI_g_stGL.p_fn_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, lWidth, lHeight, 0, GL_RGBA,
                                   GL_UNSIGNED_BYTE, d_ulPixels);

        /* mip levels: the engine halves its conversion buffer in place, level by level */
        for ( lLevel = 1 ; lLevel <= lLevels ; lLevel++ )
        {
            if ( p_ucColorTable != NULL )
            {
                GLI_vDivideBitmapSurfaceBy2Palette(GLI_gs_p_ConvertBufferMipMapping, p_ucColorTable, lHeight, lWidth);
            }
            else if ( M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexNZTexture )
            {
                GLI_vDivideBitmapSurfaceBy2NonZero(GLI_gs_p_ConvertBufferMipMapping, GLI_gs_p_ConvertBufferMipMapping,
                                                    lHeight, lWidth, M_TexUL(p_ucTexture, C_lTexChromaKey));
            }
            else
            {
                GLI_vDivideBitmapSurfaceBy2(GLI_gs_p_ConvertBufferMipMapping, GLI_gs_p_ConvertBufferMipMapping,
                                             lHeight, lWidth);
            }
            lWidth = lWidth > 1 ? lWidth >> 1 : 1;
            lHeight = lHeight > 1 ? lHeight >> 1 : 1;
            GLI_fn_vConvertTextureLevel((const unsigned int *)GLI_gs_p_ConvertBufferMipMapping, d_ulPixels,
                                        lWidth, lHeight, &stFormat, p_ucTexture);
            GLI_g_stGL.p_fn_TexImage2D(GL_TEXTURE_2D, lLevel, GL_RGBA8, lWidth, lHeight, 0, GL_RGBA,
                                       GL_UNSIGNED_BYTE, d_ulPixels);
        }
        free(d_ulPixels);

        *(GLI_tdstGLTexture **)(p_ucTexture + C_lTexSpecParam) = p_stGLTexture;
        M_TexI(p_ucTexture, C_lTexAvailable) = 1;

        if ( (unsigned long)lSlot >= ulProgressNext )
        {
            VIG_fn_vAddToProgressBar(1);
            ulProgressNext += ulProgressStep;
        }
    }
    PRF_fn_vStopChrono(PRF_C_ulFctDrvTexture, PRF_C_pvMisc);
}

void __cdecl GLI_GL3_DRV_vUnLoadTextures(void)
{
    long lSlot;

    GLI_fn_vFlushDraws(1);
    GLI_GL3_fn_vSetTexture(0, NULL);
    for ( lSlot = 0 ; lSlot < C_lNbSlots ; lSlot++ )
    {
        unsigned char *p_ucTexture;
        GLI_tdstGLTexture *p_stGLTexture;

        if ( GLI_gs_aDEFTableOfTextureMemoryChannels[lSlot] == C_ulSlotEmpty )
        {
            continue;
        }
        p_ucTexture = (unsigned char *)GLI_gs_aDEFTableOfTextureAlreadyRead[lSlot];
        if ( p_ucTexture == NULL || M_TexI(p_ucTexture, C_lTexAvailable) == 0 )
        {
            continue;
        }
        p_stGLTexture = *(GLI_tdstGLTexture **)(p_ucTexture + C_lTexSpecParam);
        if ( p_stGLTexture != NULL )
        {
            if ( GLI_g_hGLContext != NULL )
            {
                GLI_g_stGL.p_fn_DeleteTextures(1, &p_stGLTexture->uiName);
            }
            free(p_stGLTexture);
            *(GLI_tdstGLTexture **)(p_ucTexture + C_lTexSpecParam) = NULL;
            M_TexI(p_ucTexture, C_lTexAvailable) = 0;
        }
    }
}
