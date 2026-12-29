#ifndef GLM_PRIV_H
#define GLM_PRIV_H
/*
 ----------------------------------------------------------------------------------------
  GLM_priv.h : between the modern renderer's files
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"

struct GLD_tdstViewportAttributes_;
struct SCT_tdstScene_;
struct SCT_tdstSceneObject_;
struct GLI_tdstHwMatrix_;

/* the scene (SCT/SctScene.h) seen through _p_stVpt into the driver's target, outside its rendering */
long GLM_fn_bMakeScene(const GLI_tdstVKHandOver *_p_stFrame);
long GLM_fn_bDrawScene(const GLI_tdstVKHandOver *_p_stFrame, struct GLD_tdstViewportAttributes_ *_p_stVpt);
/* the device closes, idle */
void GLM_fn_vCloseScene(void);

/* ---- The images and the passes (GLM_pass.c) ---------------------------------------- */
#define GLM_C_lImageBehind      0       /* what the driver drew before the world, a copy: the pause menu's background */
#define GLM_C_lImageSceneMulti  1       /* the scene with its samples; not made without anti-aliasing */
#define GLM_C_lImageScene       2
#define GLM_C_lImageDepth       3
#define GLM_C_lImageShadow      4       /* the actors as their lights see them (GLM_shadow.c) */
#define GLM_C_lNbImages         5

/* what an image is drawn over (GLM_fn_vDrawImage) */
#define GLM_C_lTargetScene      0
#define GLM_C_lTargetDriver     1
#define GLM_C_lNbTargets        2

#define GLM_C_lMaxPasses        16

typedef struct GLM_tdstPass_
{
    const char *szName;
    uint32_t    ulReads, ulWrites;      /* 1 << GLM_C_lImage*; written whole, nothing is kept */
    long        bCopy;                  /* writes by copies, not by drawing */
    long      (*p_fn_bWanted)(const GLI_tdstVKHandOver *_p_stFrame);    /* NULL: in every frame */
    void      (*p_fn_vRecord)(const GLI_tdstVKHandOver *_p_stFrame);
} GLM_tdstPass;

long GLM_fn_bMakePasses(void);
long GLM_fn_bMakeImage(long _lImage, VkFormat _eFormat, VkImageUsageFlags _ulUsage, VkExtent2D _stExtent, VkSampleCountFlagBits _eSamples);
void GLM_fn_vDropImageOf(long _lImage);
VkImage GLM_fn_hGetImage(long _lImage);
VkImageView GLM_fn_hGetView(long _lImage);
long GLM_fn_bMakeImagePipeline(long _lTarget, VkFormat _eFormat, VkFormat _eDepthFormat, VkSampleCountFlagBits _eSamples);
void GLM_fn_vDrawImage(VkCommandBuffer _hCommands, long _lTarget, long _lImage);
void GLM_fn_vRunPasses(const GLI_tdstVKHandOver *_p_stFrame, const GLM_tdstPass *_d_stPass, long _lNbPasses);
void GLM_fn_vClosePasses(void);

/* ---- The shadow map (GLM_shadow.c) ------------------------------------------------- */
long GLM_fn_bShadowMap(void);
long GLM_fn_bMakeShadows(VkDescriptorSetLayout _hSetLayout);
void GLM_fn_vChooseShadows(const struct SCT_tdstScene_ *_p_stScene, const struct GLI_tdstHwMatrix_ *_p_stCamera);
long GLM_fn_lShadowOf(const struct SCT_tdstSceneObject_ *_p_stObject);
void GLM_fn_vAddShadowDraw(long _lShadow, const GLI_tdstVKElement *_p_stElement, VkBuffer _hEndBuffer, VkDeviceSize _ulEndOffset, uint32_t _ulIndex);
void GLM_fn_vRecordShadows(VkCommandBuffer _hCommands, VkDescriptorSet _hSet);
void GLM_fn_vCloseShadows(void);

#endif /* GLM_PRIV_H */
