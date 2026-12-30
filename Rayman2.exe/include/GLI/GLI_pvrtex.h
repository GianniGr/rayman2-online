/*
 =======================================================================================
  Name        : GLI_pvrtex.h
  Description : Dreamcast textures loaded by the engine: each texture's PowerVR data
                (RAYMAN2_DREAMCAST_LEVELS, GLI/GLI_pvrtex.c)
 =======================================================================================
 */
#ifndef __GLI_PVRTEX_H__
#define __GLI_PVRTEX_H__

#include <stdint.h>

struct GLI_tdstTexture_;

/* Forgets every texture's PowerVR data (the data itself belongs to the caller) */
extern void GLI_fn_vResetPvrTextures(void);
/* The texture's bitmap is the PowerVR texture p_ucData (lSize bytes, kept by the caller
   until the next reset); its sizes are set from it. FALSE when the table is full or the data
   is not a texture GLI/GLI_pvr.c decodes. */
extern int GLI_fn_bAddPvrTexture(struct GLI_tdstTexture_ *p_stTexture, const unsigned char *p_ucData, long lSize);
/* GLI_xLoadTextureInTexelField's source for a texture added above: its texels in the
   texel field's order. FALSE for any other texture. */
extern int GLI_fn_bLoadPvrTexture(struct GLI_tdstTexture_ *p_stTexture, uint32_t *p_ulBuffer);

#endif /* __GLI_PVRTEX_H__ */
