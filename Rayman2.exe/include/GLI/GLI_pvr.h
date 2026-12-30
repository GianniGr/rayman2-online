/*
 =======================================================================================
  Name        : GLI_pvr.h
  Description : Dreamcast textures: the texture container (LZSS) and PowerVR textures
                (RAYMAN2_DREAMCAST_LEVELS, GLI/GLI_pvr.c)
 =======================================================================================
 */
#ifndef __GLI_PVR_H__
#define __GLI_PVR_H__

/* PowerVR pixel formats */
#define GLI_C_lPvrARGB1555          0
#define GLI_C_lPvrRGB565            1
#define GLI_C_lPvrARGB4444          2
/* PowerVR data formats found in the Dreamcast data */
#define GLI_C_lPvrTwiddled          1
#define GLI_C_lPvrTwiddledMipmap    2
#define GLI_C_lPvrVQMipmap          4
#define GLI_C_lPvrRectangleTwiddled 13

#define GLI_C_lPvrCodebookSize      2048    /* VQ: 256 entries of 2x2 texels, 16 bits each */

typedef struct GLI_tdstPvrInfo_
{
    long lWidth;
    long lHeight;
    long lPixelFormat;
    long lDataFormat;
    long lDataOffset;   /* from the start of the texture: its data */
    long lDataSize;
} GLI_tdstPvrInfo;

/* Next texture of a texture container ("LZSS", then per texture its packed size + 4 and the
   packed bytes). *p_lPos: position in the container (4 at the start), moved past the texture.
   Returns the unpacked size, 0 at the end, -1 on an error or when it does not fit lDstMax. */
extern long GLI_fn_lUnpackNextPvr(const unsigned char *p_ucContainer, long lContainerSize, long *p_lPos,
                                  unsigned char *p_ucDst, long lDstMax);

/* Header of an unpacked texture (optional GBIX, then PVRT). FALSE when it is not one of the
   formats above or its data is shorter than the format needs. */
extern int GLI_fn_bGetPvrInfo(const unsigned char *p_ucTexture, long lSize, GLI_tdstPvrInfo *p_stInfo);

/* The full-size level as 32-bit texels 0xAARRGGBB, row by row from the first row of the data.
   p_ulTexels holds lWidth * lHeight texels. */
extern int GLI_fn_bDecodePvr(const unsigned char *p_ucTexture, long lSize, unsigned long *p_ulTexels);

#endif /* __GLI_PVR_H__ */
