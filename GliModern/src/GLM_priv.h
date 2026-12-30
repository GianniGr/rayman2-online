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
struct SCT_tdstSceneElement_;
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
#define GLM_C_lImageGlow        5       /* the light of what glows on its grid (GLM_glow.c) */
#define GLM_C_lImageGlowWay     6
#define GLM_C_lImageDepthOne    7       /* the depth's first sample, to read; not made without anti-aliasing */
#define GLM_C_lImageBloom       8       /* what is above white, a quarter of the size, then halved step by step (GLM_bloom.c) */
#define GLM_C_lNbBlooms         8
#define GLM_C_lImageMotion      (GLM_C_lImageBloom + GLM_C_lNbBlooms)   /* the pixels each one moved since the last picture (GLM_motion.c) */
#define GLM_C_lImageLast        (GLM_C_lImageMotion + 1)    /* that picture */
#define GLM_C_lNbImages         (GLM_C_lImageLast + 1)

/* what an image is drawn over, and how (GLM_fn_vDrawOver) */
#define GLM_C_lTargetScene      0
#define GLM_C_lTargetDriver     1
#define GLM_C_lTargetTone       2       /* the driver's, with the bloom and the tone map */
#define GLM_C_lTargetBright     3       /* the bloom's steps */
#define GLM_C_lTargetHalf       4
#define GLM_C_lTargetWider      5       /* added to what is there */
#define GLM_C_lTargetWidest     6
#define GLM_C_lTargetShow       7       /* the driver's: the motion, for tests */
#define GLM_C_lNbTargets        8

#define GLM_C_lMaxPasses        16

typedef struct GLM_tdstPass_
{
    const char *szName;
    uint32_t    ulReads, ulWrites;      /* 1 << GLM_C_lImage*; written whole, nothing is kept */
    uint32_t    ulKeeps;                /* of ulWrites: drawn over what is there */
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
void GLM_fn_vUseImage(VkCommandBuffer _hCommands, long _lImage, long _bWrite, long _bKeep, long _bCopy);
void GLM_fn_vDrawImage(VkCommandBuffer _hCommands, long _lTarget, long _lImage);
void GLM_fn_vDrawOver(VkCommandBuffer _hCommands, long _lTarget, long _lImage, long _lSecond, VkExtent2D _stExtent, float _xFirst, float _xSecond);
void GLM_fn_vDrawOverThird(VkCommandBuffer _hCommands, long _lTarget, long _lImage, long _lSecond, long _lThird, VkExtent2D _stExtent, float _xFirst, float _xSecond);
void GLM_fn_vRunPasses(const GLI_tdstVKHandOver *_p_stFrame, const GLM_tdstPass *_d_stPass, long _lNbPasses);
void GLM_fn_vClosePasses(void);

/* ---- The shadow map (GLM_shadow.c) ------------------------------------------------- */
#define GLM_C_lMaxShadows   32      /* a bit each in 32 */

/* shaders/GLM_Scene.glsl; at most 128 bytes, push constants */
typedef struct GLM_tdstShadow_
{
    float a16_xTile[16];        /* camera space to the tile's clip space, by rows */
    float a4_xAtlas[4];         /* the tile in the map: its middle, half its size */
    float a3_xCenter[3];        /* the actor's, in camera space */
    float xShare;               /* what the light gives of all light there */
    float a3_xWay[3];           /* where its light goes */
    float xSlope;               /* 1 / how far the shadow reaches */
} GLM_tdstShadow;

long GLM_fn_bShowsMap(void);
long GLM_fn_bHasShadows(void);
VkSampler GLM_fn_hGetShadowSampler(void);
uint32_t GLM_fn_ulShadowsOn(const struct SCT_tdstSceneObject_ *_p_stObject, const float *_a4_xSphere);
long GLM_fn_bMakeShadows(VkDescriptorSetLayout _hSetLayout);
void GLM_fn_vChooseShadows(const struct SCT_tdstScene_ *_p_stScene, const struct GLI_tdstHwMatrix_ *_p_stCamera,
                           const float _a4_a3_xPlane[4][3], const float *_a4_xProjection, const float *_a4_xScreen);
uint32_t GLM_fn_ulShadowsOf(const struct SCT_tdstSceneObject_ *_p_stObject);
void GLM_fn_vAddShadowDraw(uint32_t _ulShadows, const GLI_tdstVKElement *_p_stElement, VkBuffer _hEndBuffer, VkDeviceSize _ulEndOffset, uint32_t _ulIndex, long _bCutOut);
void GLM_fn_vRecordShadows(VkCommandBuffer _hCommands, VkDescriptorSet _hSet);
long GLM_fn_lGetNbShadows(void);
const VkRect2D *GLM_fn_p_stGetShadowPart(long _lShadow);
const GLM_tdstShadow *GLM_fn_p_stGetShadow(long _lShadow);
VkShaderModule GLM_fn_hCreateShadeShader(long _bFragment);
void GLM_fn_vCloseShadows(void);

/* ---- What glows (GLM_glow.c) ------------------------------------------------------- */
#define GLM_C_lMaxGlows     32

typedef struct GLM_tdstGlow_
{
    float a3_xPosition[3];      /* in camera space */
    float xReach;
    float a3_xColor[3];
} GLM_tdstGlow;

/* as the shaders read them (shaders/GLM_Scene.glsl) */
typedef struct GLM_tdstGlows_
{
    struct
    {
        float a3_xPosition[3];
        float xSpan;            /* 1 / reach^2, 0: none, and none after it */
        float a3_xColor[3];
        float xReach;
    } a_stLight[GLM_C_lMaxGlows];
} GLM_tdstGlows;

void GLM_fn_vFindGlows(const struct SCT_tdstScene_ *_p_stScene, const struct GLI_tdstHwMatrix_ *_p_stCamera, const float _a4_a3_xPlane[4][3]);
void GLM_fn_vWriteGlows(GLM_tdstGlows *_p_stOut);
long GLM_fn_bGlowsOn(const float *_a4_xSphere);
long GLM_fn_bMakeGlows(VkPipelineLayout _hLayout);
VkSampler GLM_fn_hGetGlowSampler(void);
long GLM_fn_bIsGlowWanted(const GLI_tdstVKHandOver *_p_stFrame);
void GLM_fn_vRecordGlows(VkCommandBuffer _hCommands, VkPipelineLayout _hLayout, VkDescriptorSet _hSet);
void GLM_fn_vCloseGlows(void);

/* ---- The light the scenery throws back on actors (GLM_bounce.c) --------------------- */
void GLM_fn_vGatherBounce(const struct SCT_tdstScene_ *_p_stScene);
void GLM_fn_vBounceOn(float *_a12_xOut, const struct SCT_tdstScene_ *_p_stScene, const struct SCT_tdstSceneObject_ *_p_stObject,
                      const struct GLI_tdstHwMatrix_ *_p_stCamera);
void GLM_fn_vForgetBounce(void);

/* ---- What is brighter than white (GLM_bloom.c) -------------------------------------- */
#define GLM_C_xBloom    1.2f        /* its strength */

long GLM_fn_bBlooms(void);
long GLM_fn_bTones(void);
long GLM_fn_bMakeBloom(VkExtent2D _stExtent);
void GLM_fn_vRecordBloom(VkCommandBuffer _hCommands);
void GLM_fn_vCloseBloom(void);

/* ---- What moved since the last picture (GLM_motion.c) -------------------------------- */
long GLM_fn_lShowsMotion(void);
long GLM_fn_bHasMotion(const GLI_tdstVKHandOver *_p_stFrame);
long GLM_fn_bIsLastWanted(const GLI_tdstVKHandOver *_p_stFrame);
long GLM_fn_bMakeMotion(const GLI_tdstVKHandOver *_p_stFrame, VkPipelineLayout _hLayout, VkFormat _eColorFormat, VkFormat _eDepthFormat);
void GLM_fn_vStartMotion(const GLI_tdstVKHandOver *_p_stFrame, const struct SCT_tdstScene_ *_p_stScene, const float *_a4_xProjection);
void GLM_fn_vAddMoved(const struct SCT_tdstSceneObject_ *_p_stObject, const struct SCT_tdstSceneElement_ *_p_stElement, const float *_a12_xCamera,
                      const GLI_tdstVKElement *_p_stPlace, VkBuffer _hEndBuffer, VkDeviceSize _ulEndOffset, uint32_t _ulIndex, VkCullModeFlags _ulCull);
void GLM_fn_vRecordMotion(const GLI_tdstVKHandOver *_p_stFrame, VkPipelineLayout _hLayout, VkDescriptorSet _hSet);
void GLM_fn_vRecordLast(const GLI_tdstVKHandOver *_p_stFrame);
void GLM_fn_vCloseMotion(void);

#endif /* GLM_PRIV_H */
