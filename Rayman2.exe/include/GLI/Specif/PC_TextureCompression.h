#ifndef GLI_SPECIF_PC_TEXTURECOMPRESSION_H
#define GLI_SPECIF_PC_TEXTURECOMPRESSION_H

struct GLI_tdstTexture_;
int           __cdecl GLI_lCompressTexturesSizeInX(struct GLI_tdstTexture_ *hTexture);

int           __cdecl GLI_lCompressTexturesSizeInY(struct GLI_tdstTexture_ *hTexture);

int           __cdecl GLI_lCompressTextureSize(struct GLI_tdstTexture_ *hTexture);

long __cdecl TEX_lComputeCompression(void);

#endif
