#ifndef GLI_SPECIF_PC_MATERIAL_H
#define GLI_SPECIF_PC_MATERIAL_H

typedef struct GLI_tdstAnimatedTextureNode
{
    struct GLI_tdstTexture_ *p_stTexture;
    MTH_tdxReal xDisplayTime;
    struct GLI_tdstAnimatedTextureNode *p_stNextDisplayNode;
} GLI_tdstAnimatedTextureNode;

#endif
