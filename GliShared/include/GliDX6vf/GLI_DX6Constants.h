#pragma once

#define GLI_D3DRS_ANTIALIAS          2
#define GLI_D3DRS_TEXTUREPERSPECTIVE 4
#define GLI_D3DRS_ZENABLE            7
#define GLI_D3DRS_ZWRITEENABLE       0x0e
#define GLI_D3DRS_ALPHATESTENABLE    0x0f
#define GLI_D3DRS_SRCBLEND           0x13
#define GLI_D3DRS_DESTBLEND          0x14
#define GLI_D3DRS_CULLMODE           0x16
#define GLI_D3DRS_ZFUNC              0x17
#define GLI_D3DRS_ALPHAREF           0x18
#define GLI_D3DRS_ALPHAFUNC          0x19
#define GLI_D3DRS_DITHERENABLE       0x1a
#define GLI_D3DRS_ALPHABLENDENABLE   0x1b
#define GLI_D3DRS_FOGENABLE          0x1c
#define GLI_D3DRS_SPECULARENABLE     0x1d
#define GLI_D3DRS_FOGCOLOR           0x22
#define GLI_D3DRS_COLORKEYENABLE     0x29

#define GLI_D3DCMP_GREATEREQUAL      7
#define GLI_D3DCMP_ALWAYS            8

#define GLI_D3DBLEND_ONE             2
#define GLI_D3DBLEND_SRCALPHA        5
#define GLI_D3DBLEND_INVSRCALPHA     6

#define GLI_D3DCULL_NONE             1

#define GLI_D3DTSS_COLOROP           1
#define GLI_D3DTSS_COLORARG1         2
#define GLI_D3DTSS_COLORARG2         3
#define GLI_D3DTSS_ALPHAOP           4
#define GLI_D3DTSS_ALPHAARG1         5
#define GLI_D3DTSS_ALPHAARG2         6
#define GLI_D3DTSS_ADDRESSU          0x0d
#define GLI_D3DTSS_ADDRESSV          0x0e
#define GLI_D3DTSS_MAGFILTER         0x10
#define GLI_D3DTSS_MINFILTER         0x11
#define GLI_D3DTSS_MIPFILTER         0x12

#define GLI_D3DTOP_SELECTARG1        2
#define GLI_D3DTOP_MODULATE          4

#define GLI_D3DTA_DIFFUSE            0
#define GLI_D3DTA_TEXTURE            2

#define GLI_D3DTADDRESS_WRAP         1
#define GLI_D3DTADDRESS_CLAMP        3

#define GLI_D3DTFG_LINEAR            2
#define GLI_D3DTFN_LINEAR            2
#define GLI_D3DTFP_LINEAR            2

#define GLI_D3DPT_LINELIST           2
#define GLI_D3DPT_TRIANGLELIST       4

#define GLI_D3DFVF_TLVERTEX          0x1c4

#define GLI_D3DDP_DONOTCLIP          0x04
#define GLI_D3DDP_DONOTLIGHT         0x10

/* a texture's capabilities (ulTextureCaps) */
#define GLI_C_Tex_lTiledTexture           0x00000001ul
#define GLI_C_Tex_lNZTexture              0x00000002ul
#define GLI_C_Tex_lMipMapTexture          0x00000004ul
#define GLI_C_Tex_lAlphaTexture           0x00000008ul
#define GLI_C_Tex_lNZFilteredTexture      0x00000010ul
#define GLI_C_Tex_lAddTransparencyTexture 0x00000020ul
#define GLI_C_Tex_lNoZBufferWriteTexture  0x00000040ul
#define GLI_C_Tex_lPaletteTexture         0x00000080ul
#define GLI_C_Tex_lAlphaTest              0x00000100ul
#define GLI_C_Tex_lAAATexture             0x00000200ul
#define GLI_C_Tex_lMAATexture             0x00000400ul
#define GLI_C_Tex_lProceduralTexture      0x00000800ul
#define GLI_C_Tex_lBMPTexture             0x40000000ul
#define GLI_C_Tex_lTGATexture             0x80000000ul
