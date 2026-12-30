#ifndef GLI_TEXTURE_ST_H
#define GLI_TEXTURE_ST_H

typedef struct GLI_tdstTexture_
{
    int            bIsAvailable;
    long           lTextureQuality;

    void          *p_vBitMap;
    void          *p_vColorTable;

    void          *p_stSpecParam;

    unsigned long  ulTextureCaps;

    unsigned short uwHeight;
    unsigned short uwWidth;

    unsigned short uwRealHeight;
    unsigned short uwRealWidth;

    MTH_tdxReal    xAddU;
    MTH_tdxReal    xAddV;
    int            lIncrementIsEnable;

    unsigned long  ulChromakeyColorRGBA;

    long           lNumberOfLod;
    unsigned long  ulCompressionCounter;
    unsigned long  ulTypeOfCompression;
    unsigned long  ulTypeOfMipMapping;
    struct GLI_tdstTexture_ *p_TextureOfSubstitution;

    unsigned char  ucBilinearMode;
    unsigned char  ucCyclingMode;

    char           szFileName[128];
} GLI_tdstTexture;

#endif
