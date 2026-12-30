/*
 ----------------------------------------------------------------------------------------
  GLI_TexConvert.h : the engine's textures as the renderer drivers read
  them, and their texels packed into the selected pixel format as the Direct3D 6 driver
  packs them, then widened to bytes R, G, B, A (tex_convert.c). Device-independent: the
  OpenGL and Vulkan drivers use the same code.
 ----------------------------------------------------------------------------------------
 */
#ifndef GLI_TEXCONVERT_H
#define GLI_TEXCONVERT_H

#include <stddef.h>

#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GLI/Specif/PC_DevInfo.h"
#include "GLI.h"

/* The engine's texture (GLI_tdstTexture, as the Direct3D 6 driver reads it: 0x00 available,
   0x08 bitmap, 0x0c colour table, 0x10 specific parameter, 0x14 caps, 0x18 height, 0x1a width,
   0x2c chroma key, 0x30 number of levels; the members' offsets on every target) */
#define C_lTexAvailable     offsetof(GLI_tdstTexture, bIsAvailable)
#define C_lTexBitmap        offsetof(GLI_tdstTexture, p_vBitMap)
#define C_lTexColorTable    offsetof(GLI_tdstTexture, p_vColorTable)
#define C_lTexSpecParam     offsetof(GLI_tdstTexture, p_stSpecParam)
#define C_lTexCaps          offsetof(GLI_tdstTexture, ulTextureCaps)
#define C_lTexHeight        offsetof(GLI_tdstTexture, uwHeight)
#define C_lTexWidth         offsetof(GLI_tdstTexture, uwWidth)
#define C_lTexChromaKey     offsetof(GLI_tdstTexture, ulChromakeyColorRGBA)
#define C_lTexNbLod         offsetof(GLI_tdstTexture, lNumberOfLod)

#define C_ulTexNZTexture        0x02
#define C_ulTexPaletteTexture   0x80

#define C_ulSlotEmpty       0xc0de0005u
#define C_lNbSlots          0x400

/* DDPIXELFORMAT */
#define C_ulDDPF_ALPHAPIXELS    0x00000001u
#define C_ulDDPF_RGB            0x00000040u

#define M_TexUL(Tex, Off)   (*(unsigned long *)((unsigned char *)(Tex) + (Off)))
#define M_TexI(Tex, Off)    (*(int *)((unsigned char *)(Tex) + (Off)))
#define M_TexUW(Tex, Off)   (*(unsigned short *)((unsigned char *)(Tex) + (Off)))

/* the driver's 0x20-byte format record: 4-byte fields on every target */
typedef struct tdstPixelFormat_
{
    unsigned int ulSize, ulFlags, ulFourCC, ulBitCount;
    unsigned int ulRMask, ulGMask, ulBMask, ulAMask;
} tdstPixelFormat;

/* the texture format records and the six selected ones, and the memory cost table */
void __cdecl GLI_fn_vInitTextureFormats(void);
/* one level (bytes R, G, B, A per texel) packed into p_stFormat and widened to p_ulDest */
void __cdecl GLI_fn_vConvertTextureLevel(const unsigned int *p_ulSource, unsigned int *p_ulDest,
                                         long lWidth, long lHeight, const tdstPixelFormat *p_stFormat,
                                         unsigned char *p_ucTexture);

#endif /* GLI_TEXCONVERT_H */
