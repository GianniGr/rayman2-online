/*
 ----------------------------------------------------------------------------------------
  GLM_scene.c : the modern renderer's scene pass: the triangles of the engine's scene feed
  (SCT/SctScene.h), the opaque ones from the driver's resident elements (GliVKvf.dll/src/render/vk_hw.c).
  The blended ones are sorted one by one as the original's z-sorted list, written into the frame's
  buffer in that order and drawn at once.

  What the shaders read is written once a frame into one buffer: the view, a record per
  element drawn and the objects' start colours. All textures are in one array, so a draw
  only binds its element's vertices. The depth is the renderer's own: reversed, near / z.

  Made on the device on first use, dropped when the driver closes it (GLM_fn_vCloseScene).
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "SCT/SctScene.h"
#include "GLI/GLD.h"
#include "GLI/Vpt3D.h"
#include "GLI/Specif/textu_st.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/PC_WatrPlan.h"
#include "POS/PosProto.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* SPIR-V of shaders/ (generated at build time, CMakeLists.txt) */
#include "GliModern/GLM_Shaders.h"

#define C_eSceneColorFormat     VK_FORMAT_B10G11R11_UFLOAT_PACK32  /* 16-bit float costs an MX130 0.35 ms a frame more, an Intel UHD 0.15 */
#define C_eSceneDepthFormat     VK_FORMAT_D32_SFLOAT
#define C_lMaxDraws             8192
#define C_lMaxPoints            2500            /* GLI_xSendObjectToViewportWithLights draws no larger object */
#define C_ulColorBytes          (4ul << 20)     /* the start colours of a frame: 512 K points */
#define C_lMaxBlended           8192            /* triangles; the original's list holds 2048 */
#define C_lMaxLights            1024            /* of a scene; at most 400 were seen in one */
#define C_lMaxObjectLights      8192            /* the objects' lists together */
#define C_ulLightParallel       1u
#define C_ulLightSpherical      2u
#define C_ulLightPainting       3u
#define C_ulInFrontBits         0x38D1B717ul    /* GLI_hwdrv.c: the 1/z bias of objects over coplanar ones, 1e-4 */

/* shaders/GLM_Scene.glsl */
#define C_ulStartColors  0x0001ul
#define C_ulFog          0x0002ul
#define C_ulChrome       0x0004ul
#define C_ulWave         0x0008ul
#define C_ulMorph        0x0010ul
#define C_ulGlow         0x0020ul
#define C_ulMetal        0x0040ul
#define C_ulWet          0x0080ul
#define C_lSamplerShift  8
#define C_ulTexture      0x0400ul
#define C_ulAlphaFormat  0x0800ul
#define C_ulColourKey    0x1000ul
#define C_ulAlphaTest    0x2000ul
#define C_ulAdditive     0x4000ul
#define C_ulSolid        0x8000ul
#define C_ulSoft         0x10000ul
#define C_ulWater        0x20000ul
#define C_ulPixelFog     0x40000ul
#define C_xSoftShare     0.25f       /* of half a sprite's size: so far before a wall it starts to fade */
#define C_xSoftMax       0.5f

#define C_lOpaque   0           /* the pipelines */
#define C_lCutOut   1
#define C_lGlow     2           /* more: the two for objects that a glow may reach */
#define C_lShade    4           /* a shadow over the opaque ones */
#define C_lBlended  5
#define C_lSky      6           /* the blended one's corners, over nothing */
#define C_lNbPipelines  7
#define C_xSkyDistance  100000.0f   /* behind all else */

typedef struct GLM_tdstView_
{
    float a4_xProjection[4];
    float a4_xScreen[4];
    float a4_xWaveBase[4];
    float a4_xWaveAmplitude[4];
    float a64_xWaveSine[64];
    float a4_xUp[4];
    float a44_xUnused[44];      /* the lights begin at 512: a uniform buffer's offset */
} GLM_tdstView;

/* a light of the scene, in camera space; its colour is 0 in the channels it does not light */
typedef struct GLM_tdstLight_
{
    float    a4_xColor[4];
    float    a3_xPosition[3];       /* a parallel one's: its axis */
    float    xNear2;
    float    xFar2;
    float    xSpan;                 /* 1 / (far^2 - near^2) */
    uint32_t ulKind;                /* C_ulLight* */
    uint32_t ulUnused;
} GLM_tdstLight;

/* before the draws */
#define C_ulLightOffset  sizeof(GLM_tdstView)
#define C_ulListOffset   (C_ulLightOffset + C_lMaxLights * sizeof(GLM_tdstLight))
#define C_ulGlowOffset   (C_ulListOffset + C_lMaxObjectLights * sizeof(uint32_t))
#define C_ulDrawOffset   (C_ulGlowOffset + sizeof(GLM_tdstGlows))

typedef struct GLM_tdstDraw_
{
    float a12_xCamera[12];
    float a4_xUV[4];
    float a4_xColorsMul[4];
    float a4_xColorsAdd[4];
    float a4_xFog[4];
    float a12_xBounce[12];
    float xDepthOffset;
    float xMorphRatio;
    uint32_t ulFogColor;
    uint32_t ulTexture;
    uint32_t ulFlags;
    uint32_t ulFirstColor;
    uint32_t ulFirstLight;
    uint32_t ulNbLights;
} GLM_tdstDraw;

/* a draw as the CPU sorts and records it */
typedef struct GLM_tdstDrawCall_
{
    float             xKey;         /* the object's distance, squared */
    uint32_t          ulIndex;      /* of its GLM_tdstDraw: the feed's order */
    GLI_tdstVKElement stElement;
    VkDeviceSize      ulEndOffset;  /* the vertices it morphs towards, else its own */
    VkBuffer          hEndBuffer;
    unsigned char     ucPipeline;   /* C_lOpaque or C_lCutOut, + C_lGlow */
    unsigned char     bNoZTest;
    unsigned char     bNoZWrite;
    unsigned char     bLate;        /* one of them: after the sky */
    unsigned char     ucCull;       /* GLI_C_lHwCull* */
    uint32_t          ulShadows;    /* a bit for each that may reach it */
} GLM_tdstDrawCall;

/* a corner of a blended triangle, in camera space */
typedef struct GLM_tdstCorner_
{
    float    a3_xPosition[3];
    float    a3_xNormal[3];         /* the object's */
    float    a2_xUV[2];
    uint32_t ulPoint;
    uint32_t ulDraw;
} GLM_tdstCorner;

typedef struct GLM_tdstBlended_
{
    GLM_tdstCorner a3_stCorner[3];
    uint32_t       bNoZTest;
} GLM_tdstBlended;

/* one frame in flight */
typedef struct GLM_tdstFrame_
{
    VkBuffer        hBuffer;
    VkDeviceMemory  hMemory;
    unsigned char  *p_ucMapped;
    VkDescriptorSet hSet;
    long            lFirstSampler;                          /* written into the set, -1: none */
    unsigned long   a_ulSerial[C_lVKNbTextureSlots];        /* the texture in each slot of the set */
} GLM_tdstFrame;

extern MTH3D_tdstVector stSinEffectAmp;     /* GLI/WatrPlan.c */
extern float a64_fSinTable[64];
extern MTH_tdxReal a3_lSinRLIBase[3];
extern MTH_tdxReal a3_lSinRLIAmp[3];

static VkDescriptorSetLayout GLM_gs_hSetLayout = VK_NULL_HANDLE;
static VkDescriptorPool      GLM_gs_hPool = VK_NULL_HANDLE;
static VkPipelineLayout      GLM_gs_hLayout = VK_NULL_HANDLE;
static VkPipeline            GLM_gs_a_hPipeline[C_lNbPipelines];
static VkSampleCountFlagBits GLM_gs_eSamples;               /* what they were made for */
static GLM_tdstFrame         GLM_gs_a_stFrame[C_lVKNbFrames];
static VkDeviceSize          GLM_gs_ulCornerOffset;         /* the blended triangles, after them */
static VkDeviceSize          GLM_gs_ulColorOffset;          /* the start colours in a frame's buffer */
static long                  GLM_gs_bFailed = 0;            /* said once, no scene from then on */
static GLM_tdstDrawCall      GLM_gs_a_stCall[C_lMaxDraws];
static long                  GLM_gs_lNbCalls, GLM_gs_lNbEarly;      /* the early ones are drawn before the sky */
static GLM_tdstBlended       GLM_gs_a_stBlended[C_lMaxBlended];
static uint64_t              GLM_gs_a_ulBlendedKey[C_lMaxBlended];   /* sorted: the depth's step, then the last one sent first */
static long                  GLM_gs_lNbBlended = 0;
static long                  GLM_gs_bSky = 0;               /* its two triangles are behind the blended ones' room */
static long                  GLM_gs_bFull = 0;              /* said once */

/*----------------------------------------------------------------------------------------*/
/* What is made on the device                                                              */
/*----------------------------------------------------------------------------------------*/
static long                  GLM_gs_bAboveWhite = 0;       /* something in the frame can be: colours added, or a reflection */
static long                  GLM_gs_bReadsDepth = 0;       /* the frame has soft sprites or water, which read the depth */

static void GLM_fn_vDropPipelines(void)
{
    long i;

    for ( i = 0 ; i < C_lNbPipelines ; i++ )
    {
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_a_hPipeline[i], NULL);
        GLM_gs_a_hPipeline[i] = VK_NULL_HANDLE;
    }
}

void GLM_fn_vCloseScene(void)
{
    long i;

    GLM_fn_vCloseShadows();
    GLM_fn_vCloseGlows();
    GLM_fn_vCloseBloom();
    GLM_fn_vCloseMotion();
    GLM_fn_vForgetBounce();
    GLM_fn_vClosePasses();
    GLM_fn_vDropPipelines();
    for ( i = 0 ; i < C_lVKNbFrames ; i++ )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, GLM_gs_a_stFrame[i].hBuffer, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, GLM_gs_a_stFrame[i].hMemory, NULL);
    }
    memset(GLM_gs_a_stFrame, 0, sizeof(GLM_gs_a_stFrame));
    M_VK(DestroyDescriptorPool)(GLI_g_hVKDevice, GLM_gs_hPool, NULL);
    M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, GLM_gs_hLayout, NULL);
    M_VK(DestroyDescriptorSetLayout)(GLI_g_hVKDevice, GLM_gs_hSetLayout, NULL);
    GLM_gs_hPool = VK_NULL_HANDLE;
    GLM_gs_hLayout = VK_NULL_HANDLE;
    GLM_gs_hSetLayout = VK_NULL_HANDLE;
    GLM_gs_bFailed = 0;
}

static VkShaderModule GLM_fn_hCreateShader(const uint32_t *p_ulCode, size_t ulSize)
{
    VkShaderModuleCreateInfo stInfo;
    VkShaderModule hModule = VK_NULL_HANDLE;

    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stInfo.codeSize = ulSize;
    stInfo.pCode = p_ulCode;
    M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stInfo, NULL, &hModule);
    return hModule;
}

/* the set of each frame in flight: its buffer, the samplers, every texture, the shadow map and the glows */
static long GLM_fn_bMakeSets(void)
{
    static const VkDescriptorType a_eType[9] = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                                 VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                                 VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER };
    static const uint32_t a_ulCount[9] = { 1, 1, C_lVKNbAddressModes, C_lVKNbTextureSlots, 1, 2, 1, 1, 1 };
    VkDescriptorSetLayoutBinding a_stBinding[9];
    VkDescriptorBindingFlags a_ulFlags[9];
    VkDescriptorSetLayoutBindingFlagsCreateInfo stFlags;
    VkDescriptorSetLayoutCreateInfo stSetLayout;
    VkDescriptorPoolSize a_stSize[5];
    VkDescriptorPoolCreateInfo stPool;
    VkPipelineLayoutCreateInfo stLayout;
    static const VkPushConstantRange stPush = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(GLM_tdstShadow) };    /* GLM_Shade */
    VkDeviceSize ulAlign = GLI_g_stVKDeviceProperties.limits.minStorageBufferOffsetAlignment;
    long i;

    if ( GLM_gs_hLayout != VK_NULL_HANDLE )
    {
        return 1;
    }
    if ( GLI_g_stVKDeviceProperties.limits.maxUniformBufferRange < C_lMaxLights * sizeof(GLM_tdstLight) )
    {
        return 0;       /* 48 KB; every card of a PC takes 64 */
    }
    memset(a_stBinding, 0, sizeof(a_stBinding));
    for ( i = 0 ; i < 9 ; i++ )
    {
        a_stBinding[i].binding = (uint32_t)i;
        a_stBinding[i].descriptorType = a_eType[i];
        a_stBinding[i].descriptorCount = a_ulCount[i];
        /* the fragment shader reads only the first buffer, but with the second one for the vertex shader alone an MX130 reads 0 from it */
        a_stBinding[i].stageFlags = i < 2 ? VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
        /* a frame may be handed over more than once before its flip */
        a_ulFlags[i] = i < 2 || i >= 7 ? 0 : VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
    }
    memset(&stFlags, 0, sizeof(stFlags));
    stFlags.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    stFlags.bindingCount = 9;
    stFlags.pBindingFlags = a_ulFlags;
    memset(&stSetLayout, 0, sizeof(stSetLayout));
    stSetLayout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    stSetLayout.pNext = &stFlags;
    stSetLayout.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    stSetLayout.bindingCount = 9;
    stSetLayout.pBindings = a_stBinding;
    a_stSize[0].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    a_stSize[0].descriptorCount = 2 * C_lVKNbFrames;
    a_stSize[1].type = VK_DESCRIPTOR_TYPE_SAMPLER;
    a_stSize[1].descriptorCount = C_lVKNbAddressModes * C_lVKNbFrames;
    a_stSize[2].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    a_stSize[2].descriptorCount = (C_lVKNbTextureSlots + 1) * C_lVKNbFrames;
    memset(&stPool, 0, sizeof(stPool));
    stPool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    stPool.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    stPool.maxSets = C_lVKNbFrames;
    a_stSize[3].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    a_stSize[3].descriptorCount = 3 * C_lVKNbFrames;
    a_stSize[4].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    a_stSize[4].descriptorCount = 2 * C_lVKNbFrames;
    stPool.poolSizeCount = 5;
    stPool.pPoolSizes = a_stSize;
    if ( M_VK(CreateDescriptorSetLayout)(GLI_g_hVKDevice, &stSetLayout, NULL, &GLM_gs_hSetLayout) != VK_SUCCESS
         || M_VK(CreateDescriptorPool)(GLI_g_hVKDevice, &stPool, NULL, &GLM_gs_hPool) != VK_SUCCESS )
    {
        return 0;
    }
    GLM_gs_ulColorOffset = C_ulDrawOffset + C_lMaxDraws * sizeof(GLM_tdstDraw);
    GLM_gs_ulColorOffset = (GLM_gs_ulColorOffset + ulAlign - 1) / ulAlign * ulAlign;
    GLM_gs_ulCornerOffset = GLM_gs_ulColorOffset + C_ulColorBytes;
    for ( i = 0 ; i < C_lVKNbFrames ; i++ )
    {
        GLM_tdstFrame *p_stFrame = &GLM_gs_a_stFrame[i];
        VkDescriptorSetAllocateInfo stAlloc;
        VkDescriptorBufferInfo a_stBuffer[4];
        VkWriteDescriptorSet stWrite;
        void *p_vMapped;

        memset(&stAlloc, 0, sizeof(stAlloc));
        stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        stAlloc.descriptorPool = GLM_gs_hPool;
        stAlloc.descriptorSetCount = 1;
        stAlloc.pSetLayouts = &GLM_gs_hSetLayout;
        if ( !GLI_fn_bCreateVKBuffer(GLM_gs_ulCornerOffset + 3 * (C_lMaxBlended + 2) * sizeof(GLM_tdstCorner),
                                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &p_stFrame->hBuffer,
                                     &p_stFrame->hMemory, &p_vMapped)
             || M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &p_stFrame->hSet) != VK_SUCCESS )
        {
            return 0;
        }
        p_stFrame->p_ucMapped = (unsigned char *)p_vMapped;
        p_stFrame->lFirstSampler = -1;
        a_stBuffer[0].buffer = a_stBuffer[1].buffer = a_stBuffer[2].buffer = a_stBuffer[3].buffer = p_stFrame->hBuffer;
        a_stBuffer[0].offset = 0;
        a_stBuffer[0].range = GLM_gs_ulColorOffset;
        a_stBuffer[1].offset = GLM_gs_ulColorOffset;
        a_stBuffer[1].range = C_ulColorBytes;
        a_stBuffer[2].offset = C_ulLightOffset;
        a_stBuffer[2].range = C_lMaxLights * sizeof(GLM_tdstLight);
        a_stBuffer[3].offset = C_ulListOffset;
        a_stBuffer[3].range = C_lMaxObjectLights * sizeof(uint32_t);
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = p_stFrame->hSet;
        stWrite.descriptorCount = 2;        /* goes on in the next binding */
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        stWrite.pBufferInfo = a_stBuffer;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        stWrite.dstBinding = 7;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        stWrite.pBufferInfo = &a_stBuffer[2];
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
    }
    memset(&stLayout, 0, sizeof(stLayout));
    stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    stLayout.setLayoutCount = 1;
    stLayout.pSetLayouts = &GLM_gs_hSetLayout;
    stLayout.pushConstantRangeCount = 1;
    stLayout.pPushConstantRanges = &stPush;
    return M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &GLM_gs_hLayout) == VK_SUCCESS;
}

/* the shadow map into each frame's set, once: it is never made again */
static void GLM_fn_vWriteShadowMap(void)
{
    VkDescriptorImageInfo a3_stImage[3];
    VkWriteDescriptorSet stWrite;
    long i;

    a3_stImage[0].sampler = GLM_fn_hGetShadowSampler();
    a3_stImage[0].imageView = GLM_fn_hGetView(GLM_C_lImageShadow);
    a3_stImage[1].sampler = a3_stImage[2].sampler = GLM_fn_hGetGlowSampler();
    a3_stImage[1].imageView = GLM_fn_hGetView(GLM_C_lImageGlow);
    a3_stImage[2].imageView = GLM_fn_hGetView(GLM_C_lImageGlowWay);
    a3_stImage[0].imageLayout = a3_stImage[1].imageLayout = a3_stImage[2].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    memset(&stWrite, 0, sizeof(stWrite));
    stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    for ( i = 0 ; i < C_lVKNbFrames ; i++ )
    {
        stWrite.dstSet = GLM_gs_a_stFrame[i].hSet;
        stWrite.dstBinding = 4;
        stWrite.descriptorCount = 1;
        stWrite.pImageInfo = &a3_stImage[0];
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        stWrite.dstBinding = 5;
        stWrite.descriptorCount = 2;
        stWrite.pImageInfo = &a3_stImage[1];
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
    }
}

/* R2_SOFT=0 in the environment, for tests: sprites end hard where they cut into something */
static long GLM_fn_bSoft(void)
{
    static long s_bSoft = -1;

    if ( s_bSoft < 0 )
    {
        const char *szValue = SDL_getenv("R2_SOFT");

        s_bSoft = szValue == NULL || szValue[0] != '0';
    }
    return s_bSoft;
}

/* R2_WATER=0 in the environment, for tests: water ends hard at its shore */
static long GLM_fn_bWater(void)
{
    static long s_bWater = -1;

    if ( s_bWater < 0 )
    {
        const char *szValue = SDL_getenv("R2_WATER");

        s_bWater = szValue == NULL || szValue[0] != '0';
    }
    return s_bWater;
}

/* the depth the soft sprites and the water read, into this frame's set: it is made again with the target */
static void GLM_fn_vWriteDepth(const GLI_tdstVKHandOver *_p_stFrame)
{
    long bSamples = _p_stFrame->eSamples != VK_SAMPLE_COUNT_1_BIT;
    VkDescriptorImageInfo stImage;
    VkWriteDescriptorSet stWrite;

    memset(&stImage, 0, sizeof(stImage));
    stImage.imageView = GLM_fn_hGetView(bSamples ? GLM_C_lImageDepthOne : GLM_C_lImageDepth);
    stImage.imageLayout = bSamples ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
    memset(&stWrite, 0, sizeof(stWrite));
    stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    stWrite.dstSet = GLM_gs_a_stFrame[_p_stFrame->lFrame].hSet;
    stWrite.dstBinding = 6;
    stWrite.descriptorCount = 1;
    stWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    stWrite.pImageInfo = &stImage;
    M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
}

/* the images, as large as the driver's target, with its samples */
static long GLM_fn_bMakeImages(const GLI_tdstVKHandOver *_p_stFrame)
{
    if ( !_p_stFrame->bClear
         && !GLM_fn_bMakeImage(GLM_C_lImageBehind, _p_stFrame->eColorFormat, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                               _p_stFrame->stExtent, VK_SAMPLE_COUNT_1_BIT) )
    {
        return 0;
    }
    if ( _p_stFrame->eSamples == VK_SAMPLE_COUNT_1_BIT )
    {
        GLM_fn_vDropImageOf(GLM_C_lImageSceneMulti);
        GLM_fn_vDropImageOf(GLM_C_lImageDepthOne);
    }
    else if ( !GLM_fn_bMakeImage(GLM_C_lImageSceneMulti, C_eSceneColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                                 _p_stFrame->stExtent, _p_stFrame->eSamples)
              || ((GLM_fn_bSoft() || GLM_fn_bWater()) && !GLM_fn_bMakeImage(GLM_C_lImageDepthOne, C_eSceneDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                                                       | VK_IMAGE_USAGE_SAMPLED_BIT, _p_stFrame->stExtent, VK_SAMPLE_COUNT_1_BIT)) )
    {
        return 0;
    }
    return GLM_fn_bMakeImage(GLM_C_lImageScene, C_eSceneColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                             _p_stFrame->stExtent, VK_SAMPLE_COUNT_1_BIT)
           && GLM_fn_bMakeImage(GLM_C_lImageDepth, C_eSceneDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                                | (_p_stFrame->eSamples == VK_SAMPLE_COUNT_1_BIT ? VK_IMAGE_USAGE_SAMPLED_BIT : 0),
                                _p_stFrame->stExtent, _p_stFrame->eSamples)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetScene, C_eSceneColorFormat, VK_FORMAT_UNDEFINED, _p_stFrame->eSamples)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetDriver, _p_stFrame->eColorFormat, VK_FORMAT_UNDEFINED, _p_stFrame->eSamples)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetTone, _p_stFrame->eColorFormat, VK_FORMAT_UNDEFINED, _p_stFrame->eSamples)
           && GLM_fn_bMakeBloom(_p_stFrame->stExtent);
}

/* the pipelines; made again when the target's format or samples change (the driver waited then) */
static long GLM_fn_bMakePipelines(const GLI_tdstVKHandOver *_p_stFrame)
{
    static const VkDynamicState a_eDynamic[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE,
                                                 VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE };
    /* a resident element's vertex: position, normal, UV, the point's index; a morph's end */
    static const VkVertexInputAttributeDescription a_stAttribute[7] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 },  { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12 }, { 2, 0, VK_FORMAT_R32G32_SFLOAT, 24 },
        { 3, 0, VK_FORMAT_R32_UINT, 48 },         { 4, 1, VK_FORMAT_R32G32B32_SFLOAT, 0 },  { 5, 1, VK_FORMAT_R32G32B32_SFLOAT, 12 },
        { 6, 0, VK_FORMAT_R32_UINT, 48 } };     /* not read */
    /* GLM_tdstCorner */
    static const VkVertexInputAttributeDescription a_stCornerAttribute[7] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 },  { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12 }, { 2, 0, VK_FORMAT_R32G32_SFLOAT, 24 },
        { 3, 0, VK_FORMAT_R32_UINT, 32 },         { 4, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 },  { 5, 0, VK_FORMAT_R32G32B32_SFLOAT, 12 },
        { 6, 0, VK_FORMAT_R32_UINT, 36 } };
    static const VkFormat eColorFormat = C_eSceneColorFormat;
    static const VkVertexInputBindingDescription stCornerBinding = { 0, sizeof(GLM_tdstCorner), VK_VERTEX_INPUT_RATE_VERTEX };
    static const VkVertexInputBindingDescription a_stBinding[2] = {
        { 0, 52, VK_VERTEX_INPUT_RATE_VERTEX }, { 1, 52, VK_VERTEX_INPUT_RATE_VERTEX } };
    static const VkSpecializationMapEntry a4_stEntry[4] = { { 0, 0, sizeof(VkBool32) }, { 1, sizeof(VkBool32), sizeof(VkBool32) },
                                                           { 2, 2 * sizeof(VkBool32), sizeof(VkBool32) }, { 3, 3 * sizeof(VkBool32), sizeof(VkBool32) } };
    VkBool32 a4_bKind[4];       /* cut out, blended, glow, the cut's edge as samples */
    VkSpecializationInfo stSpecialization;
    VkPipelineShaderStageCreateInfo a_stStage[2];
    VkPipelineVertexInputStateCreateInfo stVertexInput;
    VkPipelineInputAssemblyStateCreateInfo stAssembly;
    VkPipelineViewportStateCreateInfo stViewport;
    VkPipelineRasterizationStateCreateInfo stRaster;
    VkPipelineMultisampleStateCreateInfo stMultisample;
    VkPipelineDepthStencilStateCreateInfo stDepth;
    VkPipelineColorBlendAttachmentState stBlendAttachment;
    VkPipelineColorBlendStateCreateInfo stBlend;
    VkPipelineDynamicStateCreateInfo stDynamic;
    VkPipelineRenderingCreateInfo stRendering;
    VkGraphicsPipelineCreateInfo stInfo;
    VkShaderModule a2_hScene[2], a2_hShade[2];      /* the vertex shader, the fragment shader */
    long i, bMade = 1;

    if ( GLM_gs_a_hPipeline[C_lNbPipelines - 1] != VK_NULL_HANDLE && GLM_gs_eSamples == _p_stFrame->eSamples )
    {
        return 1;
    }
    GLM_fn_vDropPipelines();
    GLM_gs_eSamples = _p_stFrame->eSamples;
    memset(&stSpecialization, 0, sizeof(stSpecialization));
    stSpecialization.mapEntryCount = 4;
    stSpecialization.pMapEntries = a4_stEntry;
    stSpecialization.dataSize = sizeof(a4_bKind);
    stSpecialization.pData = a4_bKind;
    memset(a_stStage, 0, sizeof(a_stStage));
    a_stStage[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a2_hScene[0] = GLM_fn_hCreateShader(GLM_gs_a_ulSceneVertex, sizeof(GLM_gs_a_ulSceneVertex));
    a_stStage[0].pName = "main";
    a_stStage[0].pSpecializationInfo = &stSpecialization;
    a_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a2_hScene[1] = GLM_fn_hCreateShader(GLM_gs_a_ulSceneFragment, sizeof(GLM_gs_a_ulSceneFragment));
    a2_hShade[0] = GLM_fn_hCreateShadeShader(0);
    a2_hShade[1] = GLM_fn_hCreateShadeShader(1);
    a_stStage[1].pName = "main";
    a_stStage[1].pSpecializationInfo = &stSpecialization;
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    stVertexInput.vertexBindingDescriptionCount = 2;
    stVertexInput.pVertexBindingDescriptions = a_stBinding;
    stVertexInput.vertexAttributeDescriptionCount = 7;
    stVertexInput.pVertexAttributeDescriptions = a_stAttribute;
    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewport.viewportCount = 1;
    stViewport.scissorCount = 1;
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;   /* as the driver's (vk_draw.c) */
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = _p_stFrame->eSamples;
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    memset(&stBlendAttachment, 0, sizeof(stBlendAttachment));   /* alpha stays 1; without it some devices read the pixel first */
    stBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    memset(&stBlend, 0, sizeof(stBlend));
    stBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    stBlend.attachmentCount = 1;
    stBlend.pAttachments = &stBlendAttachment;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = 5;
    stDynamic.pDynamicStates = a_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.colorAttachmentCount = 1;
    stRendering.pColorAttachmentFormats = &eColorFormat;
    stRendering.depthAttachmentFormat = C_eSceneDepthFormat;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    stInfo.pNext = &stRendering;
    stInfo.stageCount = 2;
    stInfo.pStages = a_stStage;
    stInfo.pVertexInputState = &stVertexInput;
    stInfo.pInputAssemblyState = &stAssembly;
    stInfo.pViewportState = &stViewport;
    stInfo.pRasterizationState = &stRaster;
    stInfo.pMultisampleState = &stMultisample;
    stInfo.pDepthStencilState = &stDepth;
    stInfo.pColorBlendState = &stBlend;
    stInfo.pDynamicState = &stDynamic;
    stInfo.layout = GLM_gs_hLayout;
    for ( i = 0 ; i < C_lNbPipelines && bMade ; i++ )
    {
        a4_bKind[0] = i == C_lCutOut || i == C_lCutOut + C_lGlow ? VK_TRUE : VK_FALSE;
        a4_bKind[1] = i >= C_lBlended ? VK_TRUE : VK_FALSE;
        a4_bKind[2] = i >= C_lGlow ? VK_TRUE : VK_FALSE;
        a4_bKind[3] = a4_bKind[0] && _p_stFrame->eSamples != VK_SAMPLE_COUNT_1_BIT ? VK_TRUE : VK_FALSE;
        stMultisample.alphaToCoverageEnable = a4_bKind[3];     /* nothing reads the scene's alpha */
        a_stStage[0].module = i == C_lShade ? a2_hShade[0] : a2_hScene[0];
        a_stStage[1].module = i == C_lShade ? a2_hShade[1] : a2_hScene[1];
        stDepth.depthCompareOp = i == C_lShade ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL;
        if ( i == C_lShade )
        {
            stBlendAttachment.blendEnable = VK_TRUE;        /* the picture times the shader's colour */
            stBlendAttachment.srcColorBlendFactor = stBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            stBlendAttachment.dstColorBlendFactor = stBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_SRC_COLOR;
        }
        if ( i >= C_lBlended )
        {
            stVertexInput.vertexBindingDescriptionCount = 1;
            stVertexInput.pVertexBindingDescriptions = &stCornerBinding;
            stVertexInput.pVertexAttributeDescriptions = a_stCornerAttribute;
            stBlendAttachment.blendEnable = i == C_lBlended ? VK_TRUE : VK_FALSE;   /* the shader's colour has its alpha in it */
            stBlendAttachment.srcColorBlendFactor = stBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            stBlendAttachment.dstColorBlendFactor = stBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        }
        bMade = a_stStage[0].module != VK_NULL_HANDLE && a_stStage[1].module != VK_NULL_HANDLE
                && M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_a_hPipeline[i]) == VK_SUCCESS;
    }
    for ( i = 0 ; i < 2 ; i++ )
    {
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_hScene[i], NULL);
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_hShade[i], NULL);
    }
    return bMade;
}

/*----------------------------------------------------------------------------------------*/
/* The frame's data                                                                        */
/*----------------------------------------------------------------------------------------*/
/* the samplers of the frame's anisotropy into its set */
static void GLM_fn_vWriteSamplers(GLM_tdstFrame *_p_stData, long _lFirstSampler)
{
    VkDescriptorImageInfo a_stImage[C_lVKNbAddressModes];
    VkWriteDescriptorSet stWrite;
    long i;

    if ( _p_stData->lFirstSampler == _lFirstSampler )
    {
        return;
    }
    _p_stData->lFirstSampler = _lFirstSampler;
    memset(a_stImage, 0, sizeof(a_stImage));
    for ( i = 0 ; i < C_lVKNbAddressModes ; i++ )
    {
        a_stImage[i].sampler = GLI_fn_hGetVKSampler(_lFirstSampler + i);
    }
    memset(&stWrite, 0, sizeof(stWrite));
    stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    stWrite.dstSet = _p_stData->hSet;
    stWrite.dstBinding = 2;
    stWrite.descriptorCount = C_lVKNbAddressModes;
    stWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    stWrite.pImageInfo = a_stImage;
    M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
}

/* the texture's place in the frame's set, written when another one was there; its flags for the shader */
static uint32_t GLM_fn_ulTextureFlags(GLM_tdstFrame *_p_stData, const GLI_tdstTexture *_p_stTexture, uint32_t *_p_ulSlot)
{
    const GLI_tdstVKTexture *p_stVK = _p_stTexture != NULL ? (const GLI_tdstVKTexture *)_p_stTexture->p_stSpecParam : NULL;

    *_p_ulSlot = 0;
    if ( p_stVK == NULL || p_stVK->lSlot < 0 || p_stVK->hView == VK_NULL_HANDLE )
    {
        return 0;
    }
    *_p_ulSlot = (uint32_t)p_stVK->lSlot;
    if ( _p_stData->a_ulSerial[p_stVK->lSlot] != p_stVK->ulSerial )
    {
        VkDescriptorImageInfo stImage;
        VkWriteDescriptorSet stWrite;

        memset(&stImage, 0, sizeof(stImage));
        stImage.imageView = p_stVK->hView;
        stImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = _p_stData->hSet;
        stWrite.dstBinding = 3;
        stWrite.dstArrayElement = (uint32_t)p_stVK->lSlot;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        stWrite.pImageInfo = &stImage;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        _p_stData->a_ulSerial[p_stVK->lSlot] = p_stVK->ulSerial;
    }
    /* bit 1 of the cycling mode wraps U, bit 0 V; the driver's samplers count the clamped ones */
    return C_ulTexture | (p_stVK->bAlphaFormat ? C_ulAlphaFormat : 0) | (3u - (_p_stTexture->ucCyclingMode & 3u)) << C_lSamplerShift;
}

static void GLM_fn_vMakeView(GLM_tdstView *_p_stView, const GLI_tdstVKHandOver *_p_stFrame, const GLI_tdstCamera *_p_stCam)
{
    memset(_p_stView, 0, sizeof(*_p_stView));
    /* as GLI_hwdrv.c's projection */
    _p_stView->a4_xProjection[0] = _p_stCam->stScale.xX * _p_stCam->xScreen;
    _p_stView->a4_xProjection[1] = _p_stCam->stScale.xY * _p_stCam->xScreen;
    _p_stView->a4_xProjection[2] = _p_stCam->stTrans.xX;
    _p_stView->a4_xProjection[3] = _p_stCam->stTrans.xY;
    _p_stView->a4_xScreen[0] = _p_stFrame->xScreenWidth;
    _p_stView->a4_xScreen[1] = _p_stFrame->xScreenHeight;
    _p_stView->a4_xScreen[2] = _p_stCam->xNear;
    _p_stView->a4_xWaveBase[0] = a3_xSinEffectBase[0];
    _p_stView->a4_xWaveBase[1] = a3_xSinEffectBase[1];
    _p_stView->a4_xWaveBase[2] = a3_xSinEffectBase[2];
    _p_stView->a4_xWaveBase[3] = GLI_PC_g_xFloatToIntMagic;
    _p_stView->a4_xWaveAmplitude[0] = stSinEffectAmp.xX;
    _p_stView->a4_xWaveAmplitude[1] = stSinEffectAmp.xY;
    _p_stView->a4_xWaveAmplitude[2] = stSinEffectAmp.xZ;
    memcpy(_p_stView->a64_xWaveSine, a64_fSinTable, sizeof(_p_stView->a64_xWaveSine));
}

/* the clip window's four planes through the camera: a point is inside where all are positive */
static void GLM_fn_vMakePlanes(float _a4_a3_xPlane[4][3], const GLM_tdstView *_p_stView, const struct GLD_tdstViewportAttributes_ *_p_stVpt)
{
    const float *a4_xP = _p_stView->a4_xProjection;
    long i;

    memset(_a4_a3_xPlane, 0, 4 * sizeof(_a4_a3_xPlane[0]));
    _a4_a3_xPlane[0][0] = a4_xP[0];
    _a4_a3_xPlane[0][2] = a4_xP[2] - (float)_p_stVpt->dwClipLeftInPix + 1.0f;
    _a4_a3_xPlane[1][0] = -a4_xP[0];
    _a4_a3_xPlane[1][2] = (float)_p_stVpt->dwClipRightInPix + 1.0f - a4_xP[2];
    _a4_a3_xPlane[2][1] = a4_xP[1];
    _a4_a3_xPlane[2][2] = a4_xP[3] - (float)_p_stVpt->dwClipTopInPix + 1.0f;
    _a4_a3_xPlane[3][1] = -a4_xP[1];
    _a4_a3_xPlane[3][2] = (float)_p_stVpt->dwClipBottomInPix + 1.0f - a4_xP[3];
    for ( i = 0 ; i < 4 ; i++ )
    {
        float *a3_x = _a4_a3_xPlane[i];
        float xLength = sqrtf(a3_x[0] * a3_x[0] + a3_x[1] * a3_x[1] + a3_x[2] * a3_x[2]);

        if ( xLength > 0.0f )
        {
            a3_x[0] /= xLength;
            a3_x[1] /= xLength;
            a3_x[2] /= xLength;
        }
    }
}

/* object to camera, by rows; an object that turns to the camera is turned here, as the original's draw does */
static void GLM_fn_vObjectToCamera(float *_a12_xRow, const SCT_tdstSceneObject *_p_stObject, const GLI_tdstHwMatrix *_p_stCamera,
                                   struct GLD_tdstViewportAttributes_ *_p_stVpt)
{
    GLI_tdstHwMatrix stTurned;
    const float *a16_xO = _p_stObject->stMatrix.a16_xValue, *a16_xC = _p_stCamera->a16_xValue;
    long lRow, lColumn;

    if ( _p_stObject->ulFlags & SCT_C_ulSceneLookAt )
    {
        POS_tdstCompletePosition stPosition;
        MTH3D_tdstVector a4_stColumn[4];

        for ( lColumn = 0 ; lColumn < 4 ; lColumn++ )
        {
            a4_stColumn[lColumn].xX = a16_xO[4 * lColumn];
            a4_stColumn[lColumn].xY = a16_xO[4 * lColumn + 1];
            a4_stColumn[lColumn].xZ = a16_xO[4 * lColumn + 2];
        }
        POS_fn_vSetIdentityMatrix(&stPosition);
        POS_fn_vSetTransformMatrix(&stPosition, &a4_stColumn[0], &a4_stColumn[1], &a4_stColumn[2]);
        POS_fn_vSetTranslationVector(&stPosition, &a4_stColumn[3]);
        GEO_vTurnLookAt(_p_stObject->p_stGeo, _p_stVpt, &stPosition);
        GLI_fn_vHwMatrixOfPosition(&stTurned, &stPosition);
        a16_xO = stTurned.a16_xValue;
    }
    for ( lRow = 0 ; lRow < 3 ; lRow++ )
    {
        for ( lColumn = 0 ; lColumn < 4 ; lColumn++ )
        {
            _a12_xRow[4 * lRow + lColumn] = a16_xC[lRow] * a16_xO[4 * lColumn] + a16_xC[4 + lRow] * a16_xO[4 * lColumn + 1]
                                            + a16_xC[8 + lRow] * a16_xO[4 * lColumn + 2] + (lColumn == 3 ? a16_xC[12 + lRow] : 0.0f);
        }
    }
}

/* false: its sphere is outside the clip window or behind the camera. The sphere in camera space: centre and radius, 0: none */
static long GLM_fn_bSeen(const SCT_tdstSceneObject *_p_stObject, const float *_a12_xRow, const float _a4_a3_xPlane[4][3], float *_a4_xSphere)
{
    const MTH3D_tdstVector *p_stC = &_p_stObject->p_stGeo->xBoudingSphereCenter;
    float *a3_xC = _a4_xSphere, xScale = 0.0f, xRadius = _p_stObject->p_stGeo->xBoudingSphereRadius;
    long i;

    for ( i = 0 ; i < 3 ; i++ )
    {
        float xLength = _a12_xRow[i] * _a12_xRow[i] + _a12_xRow[4 + i] * _a12_xRow[4 + i] + _a12_xRow[8 + i] * _a12_xRow[8 + i];

        a3_xC[i] = _a12_xRow[4 * i] * p_stC->xX + _a12_xRow[4 * i + 1] * p_stC->xY + _a12_xRow[4 * i + 2] * p_stC->xZ + _a12_xRow[4 * i + 3];
        xScale = xLength > xScale ? xLength : xScale;
    }
    xRadius *= sqrtf(xScale);
    _a4_xSphere[3] = xRadius;
    if ( !(xRadius > 0.0f) )
    {
        return 1;
    }
    if ( _p_stObject->ulFlags & SCT_C_ulSceneWave )
    {
        xRadius += (stSinEffectAmp.xX + stSinEffectAmp.xY + stSinEffectAmp.xZ) * 2.0f;
    }
    if ( a3_xC[2] < -xRadius )
    {
        return 0;
    }
    for ( i = 0 ; i < 4 ; i++ )
    {
        if ( a3_xC[0] * _a4_a3_xPlane[i][0] + a3_xC[1] * _a4_a3_xPlane[i][1] + a3_xC[2] * _a4_a3_xPlane[i][2] < -xRadius )
        {
            return 0;
        }
    }
    return 1;
}

static void GLM_fn_vSayFull(void)
{
    if ( !GLM_gs_bFull )
    {
        SDL_Log("GliModern: more to draw than fits, %d elements, %d blended triangles or %d lights", C_lMaxDraws, C_lMaxBlended, C_lMaxLights);
    }
    GLM_gs_bFull = 1;
}

/* the scene's lights into the frame's buffer (GLI_vSendObjectToLights). No spot light is in any level, and a box light
   (GLI_C_lParallelLight_With_Limit) lights no object that has a sphere: both are left out */
static void GLM_fn_vWriteLights(GLM_tdstFrame *_p_stData, const SCT_tdstScene *_p_stScene, const GLI_tdstHwMatrix *_p_stCamera)
{
    GLM_tdstLight *d_stOut = (GLM_tdstLight *)(_p_stData->p_ucMapped + C_ulLightOffset);
    const float *a16_xC = _p_stCamera->a16_xValue;
    long i, k;

    if ( _p_stScene->lNbLights > C_lMaxLights )
    {
        GLM_fn_vSayFull();
    }
    for ( i = 0 ; i < _p_stScene->lNbLights && i < C_lMaxLights ; i++ )
    {
        const GLI_tdstLight *p_stLight = _p_stScene->d_stLight[i].p_stLight;
        const MTH3D_tdstMatrix *p_stRotation = &p_stLight->stMatrix.stRotationMatrixPriv;
        const MTH3D_tdstVector *p_stAt = &p_stLight->stMatrix.stTranslationVectorPriv;
        GLM_tdstLight stLight;

        memset(&stLight, 0, sizeof(stLight));
        if ( p_stLight->lTypeOfLight == GLI_C_lParallelLight )
        {
            stLight.ulKind = C_ulLightParallel;
            for ( k = 0 ; k < 3 ; k++ )
            {
                stLight.a3_xPosition[k] = a16_xC[k] * p_stRotation->stCol_0.xZ + a16_xC[4 + k] * p_stRotation->stCol_1.xZ
                                          + a16_xC[8 + k] * p_stRotation->stCol_2.xZ;
            }
        }
        else if ( p_stLight->lTypeOfLight == GLI_C_lSphericalLight )
        {
            stLight.ulKind = p_stLight->bIsPainting ? C_ulLightPainting : C_ulLightSpherical;
            for ( k = 0 ; k < 3 ; k++ )
            {
                stLight.a3_xPosition[k] = a16_xC[k] * p_stAt->xX + a16_xC[4 + k] * p_stAt->xY + a16_xC[8 + k] * p_stAt->xZ + a16_xC[12 + k];
            }
            stLight.xNear2 = p_stLight->xNear * p_stLight->xNear;
            stLight.xFar2 = p_stLight->xFar * p_stLight->xFar;
            stLight.xSpan = stLight.xNear2 != stLight.xFar2 ? 1.0f / (stLight.xFar2 - stLight.xNear2) : 1.0f;
        }
        else
        {
            continue;       /* in no object's list */
        }
        if ( p_stLight->ucIsAlpha != 1 )
        {
            stLight.a4_xColor[0] = p_stLight->stColor.xR;
            stLight.a4_xColor[1] = p_stLight->stColor.xG;
            stLight.a4_xColor[2] = p_stLight->stColor.xB;
        }
        /* GLI_vSendObjectToSphericalLightMain takes a value over 2 for 0, the other two for 2 */
        if ( p_stLight->ucIsAlpha <= 1 || (p_stLight->ucIsAlpha > 2 && stLight.ulKind == C_ulLightSpherical) )
        {
            stLight.a4_xColor[3] = p_stLight->stColor.xA;
        }
        memcpy(&d_stOut[i], &stLight, sizeof(stLight));
    }
}

/* the object's lights: the sum of the ambient ones (GLI_vSendObjectToAmbientLight), the others that reach its
   sphere into the frame's lists. Gives their number */
static long GLM_fn_lListLights(GEO_tdstColor *_p_stSum, GLM_tdstFrame *_p_stData, long _lFirst, const SCT_tdstScene *_p_stScene,
                               const SCT_tdstSceneObject *_p_stObject, const GLI_tdstHwMatrix *_p_stCamera, const float *_a4_xSphere)
{
    uint32_t *d_ulOut = (uint32_t *)(_p_stData->p_ucMapped + C_ulListOffset) + _lFirst;
    const float *a16_xC = _p_stCamera->a16_xValue;
    long i, k, lNb = 0;

    memset(_p_stSum, 0, sizeof(*_p_stSum));
    for ( i = 0 ; i < _p_stObject->lNbLights ; i++ )
    {
        long lLight = _p_stScene->d_lObjectLight[_p_stObject->lFirstLight + i];
        const GLI_tdstLight *p_stLight = _p_stScene->d_stLight[lLight].p_stLight;

        if ( !p_stLight->b_lOnOff )
        {
            continue;
        }
        if ( p_stLight->lTypeOfLight == GLI_C_lAmbientLight )
        {
            if ( p_stLight->ucIsAlpha != 1 )
            {
                _p_stSum->xR += p_stLight->stColor.xR;
                _p_stSum->xG += p_stLight->stColor.xG;
                _p_stSum->xB += p_stLight->stColor.xB;
            }
            if ( p_stLight->ucIsAlpha <= 1 )
            {
                _p_stSum->xA += p_stLight->stColor.xA;
            }
            continue;
        }
        if ( (p_stLight->lTypeOfLight != GLI_C_lParallelLight && p_stLight->lTypeOfLight != GLI_C_lSphericalLight) || lLight >= C_lMaxLights )
        {
            continue;
        }
        if ( p_stLight->lTypeOfLight == GLI_C_lSphericalLight && _a4_xSphere[3] > 0.0f )
        {
            const MTH3D_tdstVector *p_stAt = &p_stLight->stMatrix.stTranslationVectorPriv;
            float xReach = p_stLight->xFar + _a4_xSphere[3], xDistance = 0.0f;

            for ( k = 0 ; k < 3 ; k++ )
            {
                float xPart = a16_xC[k] * p_stAt->xX + a16_xC[4 + k] * p_stAt->xY + a16_xC[8 + k] * p_stAt->xZ + a16_xC[12 + k] - _a4_xSphere[k];

                xDistance += xPart * xPart;
            }
            if ( xDistance > xReach * xReach )
            {
                continue;
            }
        }
        if ( _lFirst + lNb == C_lMaxObjectLights )
        {
            GLM_fn_vSayFull();
            break;
        }
        d_ulOut[lNb++] = (uint32_t)lLight;
    }
    return lNb;
}

/* the wave effect's colours in place of the start colours, alpha stays (GLI_DoSinusEffetOnRLI) */
static void GLM_fn_vWaveColors(ISI_tdstColor *_d_stColor, const GEO_tdstGeometricObject *_p_stGeo)
{
    long i;

    for ( i = 0 ; i < _p_stGeo->xNbPoints ; i++ )
    {
        const MTH3D_tdstVector *p_stPoint = &_p_stGeo->d_stListOfPoints[i];
        float xPhase = a3_xSinEffectBase[0] + (p_stPoint->xY + p_stPoint->xZ + p_stPoint->xX) + GLI_PC_g_xFloatToIntMagic;
        uint32_t ulPhase;
        float xSine;

        memcpy(&ulPhase, &xPhase, sizeof(ulPhase));
        xSine = a64_fSinTable[ulPhase & 0x3f] * 256.0f;
        _d_stColor[i].xRed = (ISI_tdxColorComp)(a3_lSinRLIBase[0] * 256.0f + xSine * a3_lSinRLIAmp[0]);
        _d_stColor[i].xGreen = (ISI_tdxColorComp)(a3_lSinRLIBase[1] * 256.0f + xSine * a3_lSinRLIAmp[1]);
        _d_stColor[i].xBlue = (ISI_tdxColorComp)(a3_lSinRLIBase[2] * 256.0f + xSine * a3_lSinRLIAmp[2]);
    }
}

/* the sector's fog as the driver ramps it (GLI_UpdateFogParameters, GLI_DRV_vComputeFogEffect) */
static uint32_t GLM_fn_ulFogColor(const GEO_tdstColor *_p_stColor)
{
    return (uint32_t)(_p_stColor->xR * 255.0f) | (uint32_t)(_p_stColor->xG * 255.0f) << 8 | (uint32_t)(_p_stColor->xB * 255.0f) << 16;
}

/* R2_FOG=0 in the environment, for tests: the fog is limited at each point, as the original does */
static long GLM_fn_bPixelFog(void)
{
    static long s_bPixelFog = -1;

    if ( s_bPixelFog < 0 )
    {
        const char *szValue = SDL_getenv("R2_FOG");

        s_bPixelFog = szValue == NULL || szValue[0] != '0';
    }
    return s_bPixelFog;
}

/* the draw's flags for it */
static uint32_t GLM_fn_ulMakeFog(GLM_tdstDraw *_p_stDraw, const tdstFogParams *_p_stFog)
{
    float xNear = _p_stFog->xBlendStart * (1.0f / 255.0f), xFar = _p_stFog->xBlendEnd * (1.0f / 255.0f);
    float xRange = _p_stFog->xDepthEnd - _p_stFog->xDepthStart, xOffset = 0.0f, xSlope = 0.0f;

    if ( xRange != 0.0f )
    {
        xSlope = (xFar - xNear) / xRange;
        if ( xNear == 0.0f )
        {
            xOffset = _p_stFog->xDepthStart;
        }
        else if ( xFar != xNear )
        {
            xOffset = (xFar * _p_stFog->xDepthStart - xNear * _p_stFog->xDepthEnd) / (xFar - xNear);
        }
        else
        {
            /* the driver divides by 0: no fog up to an endless offset, else the fog's colour alone */
            xOffset = xFar * _p_stFog->xDepthStart - xNear * _p_stFog->xDepthEnd > 0.0f ? 1e30f : -1e30f;
            xSlope = 1.0f;
        }
    }
    _p_stDraw->a4_xFog[0] = xOffset;
    _p_stDraw->a4_xFog[1] = xSlope;
    _p_stDraw->a4_xFog[2] = _p_stFog->xDepthEnd;
    _p_stDraw->a4_xFog[3] = (float)(long)((1.0f - xFar) * 255.0f) / 255.0f;
    _p_stDraw->ulFogColor = GLM_fn_ulFogColor(&_p_stFog->stColor);
    return xSlope > 0.0f && xFar != xNear && GLM_fn_bPixelFog() ? C_ulFog | C_ulPixelFog : C_ulFog;
}

/* R2_SHINE=0 in the environment, for tests: nothing shines */
static long GLM_fn_bShine(void)
{
    static long s_bShine = -1;

    if ( s_bShine < 0 )
    {
        const char *szValue = SDL_getenv("R2_SHINE");

        s_bShine = szValue == NULL || szValue[0] != '0';
    }
    return s_bShine;
}

/* what the shader does with a material, its texture's place in the set */
static uint32_t GLM_fn_ulMaterialFlags(GLM_tdstFrame *_p_stData, const GLI_tdstSceneMaterial *_p_stMaterial, uint32_t *_p_ulSlot)
{
    uint32_t ulFlags = GLM_fn_ulTextureFlags(_p_stData, _p_stMaterial->p_stTexture, _p_ulSlot);

    if ( _p_stMaterial->ulFlags & GLI_C_ulSceneChrome ) ulFlags |= C_ulChrome;
    if ( _p_stMaterial->ulFlags & GLI_C_ulSceneColourKey ) ulFlags |= C_ulColourKey;
    if ( _p_stMaterial->ulFlags & GLI_C_ulSceneAlphaTest ) ulFlags |= C_ulAlphaTest;
    if ( _p_stMaterial->ulFlags & GLI_C_ulSceneAdditive ) ulFlags |= C_ulAdditive;
    if ( (ulFlags & (C_ulTexture | C_ulAdditive)) == C_ulTexture && GLM_fn_bShine() )
    {
        long lSurface = ((const GLI_tdstVKTexture *)_p_stMaterial->p_stTexture->p_stSpecParam)->lSurface;

        ulFlags |= lSurface == C_lVKSurfaceMetal ? C_ulMetal : lSurface == C_lVKSurfaceWet || lSurface == C_lVKSurfaceWater ? C_ulWet : 0;
    }
    return ulFlags;
}

/* a picture's record: one colour, no lights, its texture as it is */
static void GLM_fn_vMakePicture(GLM_tdstDraw *_p_stDraw, GLM_tdstFrame *_p_stData, const GLI_tdstSceneMaterial *_p_stMaterial)
{
    unsigned int uiColor = GLI_fn_uiGetSceneSpriteColor(_p_stMaterial);

    memset(_p_stDraw, 0, sizeof(*_p_stDraw));
    _p_stDraw->a4_xUV[2] = _p_stDraw->a4_xUV[3] = 1.0f;
    /* the shader's 512 is the packed bytes' */
    _p_stDraw->a4_xColorsAdd[0] = (float)(uiColor >> 16 & 0xff) / 512.0f;
    _p_stDraw->a4_xColorsAdd[1] = (float)(uiColor >> 8 & 0xff) / 512.0f;
    _p_stDraw->a4_xColorsAdd[2] = (float)(uiColor & 0xff) / 512.0f;
    _p_stDraw->a4_xColorsAdd[3] = (float)(uiColor >> 24) / 512.0f;
    _p_stDraw->ulFlags = GLM_fn_ulMaterialFlags(_p_stData, _p_stMaterial, &_p_stDraw->ulTexture) & ~(uint32_t)C_ulChrome;
    if ( !(_p_stMaterial->ulFlags & GLI_C_ulSceneBlended) )
    {
        _p_stDraw->ulFlags = (_p_stDraw->ulFlags | C_ulSolid) & ~(uint32_t)C_ulAdditive;
    }
    GLM_gs_bAboveWhite |= (_p_stDraw->ulFlags & C_ulAdditive) != 0;
}

/* room for a triangle in GLM_gs_a_stBlended, NULL: full. The key is the original's (GLI_InsertListNode): the upper
   half of the farthest corner's 0.25 / z as a float, and of the same one the last triangle sent is drawn first */
static GLM_tdstBlended *GLM_fn_p_stNewBlended(float _xInverse, long _bNoZTest)
{
    GLM_tdstBlended *p_stBlended = &GLM_gs_a_stBlended[GLM_gs_lNbBlended];
    uint32_t ulBits;

    if ( GLM_gs_lNbBlended == C_lMaxBlended )
    {
        GLM_fn_vSayFull();
        return NULL;
    }
    memcpy(&ulBits, &_xInverse, sizeof(ulBits));
    GLM_gs_a_ulBlendedKey[GLM_gs_lNbBlended] = (uint64_t)(ulBits >> 16) << 32 | (uint32_t)(C_lMaxBlended - 1 - GLM_gs_lNbBlended);
    p_stBlended->bNoZTest = _bNoZTest != 0;
    GLM_gs_lNbBlended++;
    return p_stBlended;
}

/* a blended element's triangles */
static void GLM_fn_vAddBlended(const GEO_tdstGeometricObject *_p_stGeo, const GEO_tdstElementIndexedTriangles *_p_stElement,
                               const float (*_a_a3_xCamera)[3], const GLM_tdstView *_p_stView, long _lCull, float _xDepthOffset, uint32_t _ulDraw, long _bNoZTest)
{
    float xNear = _p_stView->a4_xScreen[2];
    float xSide = _p_stView->a4_xProjection[0] * _p_stView->a4_xProjection[1] < 0.0f ? -1.0f : 1.0f;
    long lFace, lCorner;

    for ( lFace = 0 ; lFace < _p_stElement->xNbFaces ; lFace++ )
    {
        const ACP_tdxIndex *a3_xIndex = _p_stElement->d_stListOfFacesTripled[lFace].a3_xIndex;
        const float *p_xA = _a_a3_xCamera[a3_xIndex[0]], *p_xB = _a_a3_xCamera[a3_xIndex[1]], *p_xC = _a_a3_xCamera[a3_xIndex[2]];
        GLM_tdstBlended *p_stBlended;
        float xFar = SDL_max(p_xA[2], SDL_max(p_xB[2], p_xC[2])), xTurn;

        if ( !(xFar > xNear) )
        {
            continue;
        }
        if ( _lCull != GLI_C_lHwCullNone )
        {
            /* the side the camera sees, as the area on the screen has its sign */
            xTurn = xSide * (p_xA[0] * (p_xB[1] * p_xC[2] - p_xB[2] * p_xC[1]) + p_xA[1] * (p_xB[2] * p_xC[0] - p_xB[0] * p_xC[2])
                             + p_xA[2] * (p_xB[0] * p_xC[1] - p_xB[1] * p_xC[0]));
            if ( _lCull == GLI_C_lHwCullNegative ? xTurn >= 0.0f : xTurn <= 0.0f )
            {
                continue;
            }
        }
        p_stBlended = GLM_fn_p_stNewBlended(0.25f / xFar + _xDepthOffset, _bNoZTest);
        if ( p_stBlended == NULL )
        {
            return;
        }
        for ( lCorner = 0 ; lCorner < 3 ; lCorner++ )
        {
            GLM_tdstCorner *p_stCorner = &p_stBlended->a3_stCorner[lCorner];
            long lPoint = a3_xIndex[lCorner];

            memcpy(p_stCorner->a3_xPosition, _a_a3_xCamera[lPoint], sizeof(p_stCorner->a3_xPosition));
            memset(p_stCorner->a3_xNormal, 0, sizeof(p_stCorner->a3_xNormal));
            if ( _p_stGeo->d_stListOfPointsNormals != NULL )
            {
                memcpy(p_stCorner->a3_xNormal, &_p_stGeo->d_stListOfPointsNormals[lPoint], sizeof(p_stCorner->a3_xNormal));
            }
            p_stCorner->a2_xUV[0] = p_stCorner->a2_xUV[1] = 0.0f;
            if ( _p_stElement->xNbElementUV > 0 && _p_stElement->d_stListOfFacesTripledIndexUV != NULL && _p_stElement->d_stListOfElementUV != NULL )
            {
                const ACP_tdst2DUVValues *p_stUV = &_p_stElement->d_stListOfElementUV[_p_stElement->d_stListOfFacesTripledIndexUV[lFace].a3_xIndex[lCorner]];

                p_stCorner->a2_xUV[0] = p_stUV->xU;
                p_stCorner->a2_xUV[1] = p_stUV->xV;
            }
            p_stCorner->ulPoint = (uint32_t)lPoint;
            p_stCorner->ulDraw = _ulDraw;
        }
    }
}

/* the two triangles of a picture with these corners, the texture's right, left, left and right, bottom first */
static void GLM_fn_vMakeQuad(GLM_tdstCorner *_a6_stOut, const float (*_a4_a3_xCamera)[3], const float (*_a4_a2_xUV)[2], uint32_t _ulDraw)
{
    static const unsigned char s_a6_ucCorner[6] = { 0, 1, 2, 3, 2, 0 };
    long i;

    memset(_a6_stOut, 0, 6 * sizeof(*_a6_stOut));
    for ( i = 0 ; i < 6 ; i++ )
    {
        memcpy(_a6_stOut[i].a3_xPosition, _a4_a3_xCamera[s_a6_ucCorner[i]], sizeof(_a6_stOut[i].a3_xPosition));
        memcpy(_a6_stOut[i].a2_xUV, _a4_a2_xUV[s_a6_ucCorner[i]], sizeof(_a6_stOut[i].a2_xUV));
        _a6_stOut[i].ulDraw = _ulDraw;
    }
}

/* a pixel of the screen, at this depth in camera space */
static void GLM_fn_vPixelToCamera(float *_a3_xOut, float _xX, float _xY, float _xZ, const GLM_tdstView *_p_stView)
{
    _a3_xOut[0] = (_xX - _p_stView->a4_xProjection[2]) * _xZ / _p_stView->a4_xProjection[0];
    _a3_xOut[1] = (_xY - _p_stView->a4_xProjection[3]) * _xZ / _p_stView->a4_xProjection[1];
    _a3_xOut[2] = _xZ;
}

static int SDLCALL GLM_fn_iCompareKeys(const void *_p_vA, const void *_p_vB)
{
    uint64_t ulA = *(const uint64_t *)_p_vA, ulB = *(const uint64_t *)_p_vB;

    return ulA < ulB ? -1 : ulA > ulB;
}

/* the blended triangles, sorted, into the frame's buffer */
static void GLM_fn_vWriteBlended(GLM_tdstFrame *_p_stData)
{
    unsigned char *p_ucOut = _p_stData->p_ucMapped + GLM_gs_ulCornerOffset;
    long i;

    SDL_qsort(GLM_gs_a_ulBlendedKey, (size_t)GLM_gs_lNbBlended, sizeof(GLM_gs_a_ulBlendedKey[0]), GLM_fn_iCompareKeys);
    for ( i = 0 ; i < GLM_gs_lNbBlended ; i++ )
    {
        const GLM_tdstBlended *p_stBlended = &GLM_gs_a_stBlended[C_lMaxBlended - 1 - (uint32_t)GLM_gs_a_ulBlendedKey[i]];

        memcpy(p_ucOut + (size_t)i * sizeof(p_stBlended->a3_stCorner), p_stBlended->a3_stCorner, sizeof(p_stBlended->a3_stCorner));
    }
}

/* the sprites of an object (_lObject) or the particles and tints (-1) from _lSprite on, into the blended list: solid
   ones too, sorted among the others they cover what is behind. Gives the first sprite after them */
static long GLM_fn_lAddSprites(GLM_tdstFrame *_p_stData, const SCT_tdstScene *_p_stScene, const GLM_tdstView *_p_stView,
                               const struct GLD_tdstViewportAttributes_ *_p_stVpt, long _lSprite, long _lObject, long *_p_lNbDraws)
{
    static const float s_a4_a2_xUV[4][2] = { { 1.0f, 1.0f }, { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f } };
    static const float s_a4_xX[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, s_a4_xY[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
    static const uint32_t s_ulInFront = C_ulInFrontBits;
    const SCT_tdstSceneObject *p_stObject = _lObject >= 0 ? &_p_stScene->d_stObject[_lObject] : NULL;
    const tdstFogParams *p_stFog = NULL;
    GLM_tdstDraw *d_stOut = (GLM_tdstDraw *)(_p_stData->p_ucMapped + C_ulDrawOffset);
    GLM_tdstDraw stDraw, stLast;
    long i, bLast = 0;

    if ( p_stObject != NULL && p_stObject->lSector >= 0 && _p_stScene->d_stSector[p_stObject->lSector].bFog )
    {
        p_stFog = &_p_stScene->d_stSector[p_stObject->lSector].stFog;
    }
    memset(&stDraw, 0, sizeof(stDraw));
    for ( ; _lSprite < _p_stScene->lNbSprites && _p_stScene->d_stSprite[_lSprite].lObject == _lObject ; _lSprite++ )
    {
        const SCT_tdstSceneSprite *p_stSprite = &_p_stScene->d_stSprite[_lSprite];
        const GLI_tdstSceneMaterial *p_stMaterial = &p_stSprite->stMaterial;
        long bScreen = (p_stSprite->ulFlags & SCT_C_ulSceneScreen) != 0;
        long bNoZTest = bScreen || (p_stMaterial->ulFlags & GLI_C_ulSceneNoZTest) != 0;
        GLM_tdstBlended *p_stFirst, *p_stSecond;
        GLM_tdstCorner a6_stCorner[6];
        float a4_a3_xCamera[4][3];

        /* a mirror's surface is sent with the mirror's view only */
        if ( p_stObject != NULL && (p_stObject->ulFlags & SCT_C_ulSceneMirror) )
        {
            continue;
        }
        for ( i = 0 ; i < 4 ; i++ )
        {
            MTH3D_tdstVector stWorld, stInCamera;

            stWorld.xX = p_stSprite->stCenter.xX + s_a4_xX[i] * p_stSprite->stAxisX.xX + s_a4_xY[i] * p_stSprite->stAxisY.xX;
            stWorld.xY = p_stSprite->stCenter.xY + s_a4_xX[i] * p_stSprite->stAxisX.xY + s_a4_xY[i] * p_stSprite->stAxisY.xY;
            stWorld.xZ = p_stSprite->stCenter.xZ + s_a4_xX[i] * p_stSprite->stAxisX.xZ + s_a4_xY[i] * p_stSprite->stAxisY.xZ;
            if ( bScreen )
            {
                GLM_fn_vPixelToCamera(a4_a3_xCamera[i], stWorld.xX * 0.01f * (float)_p_stVpt->dwWidth, stWorld.xY * 0.01f * (float)_p_stVpt->dwHeight,
                                      2.0f * _p_stView->a4_xScreen[2], _p_stView);
                continue;
            }
            POS_fn_vMulMatrixVertex(&stInCamera, (POS_tdstCompletePosition *)&_p_stScene->stCamera, &stWorld);
            a4_a3_xCamera[i][0] = stInCamera.xX;
            a4_a3_xCamera[i][1] = stInCamera.xY;
            a4_a3_xCamera[i][2] = stInCamera.xZ;
        }
        if ( !(SDL_max(SDL_max(a4_a3_xCamera[0][2], a4_a3_xCamera[1][2]), SDL_max(a4_a3_xCamera[2][2], a4_a3_xCamera[3][2])) > _p_stView->a4_xScreen[2]) )
        {
            continue;
        }
        GLM_fn_vMakePicture(&stDraw, _p_stData, p_stMaterial);
        if ( p_stObject != NULL && (p_stMaterial->ulFlags & GLI_C_ulSceneInFront) )
        {
            memcpy(&stDraw.xDepthOffset, &s_ulInFront, sizeof(s_ulInFront));
        }
        if ( p_stFog != NULL && !(p_stMaterial->ulFlags & GLI_C_ulSceneNoFog) )
        {
            stDraw.ulFlags |= GLM_fn_ulMakeFog(&stDraw, p_stFog);
        }
        stDraw.xMorphRatio = 0.0f;
        if ( (p_stSprite->ulFlags & SCT_C_ulSceneFacing) && !bNoZTest && stDraw.xDepthOffset == 0.0f && GLM_fn_bSoft() )
        {
            const MTH3D_tdstVector *p_stX = &p_stSprite->stAxisX, *p_stY = &p_stSprite->stAxisY;
            float xHalf = SDL_min(p_stX->xX * p_stX->xX + p_stX->xY * p_stX->xY + p_stX->xZ * p_stX->xZ,
                                  p_stY->xX * p_stY->xX + p_stY->xY * p_stY->xY + p_stY->xZ * p_stY->xZ);

            stDraw.ulFlags |= C_ulSoft;
            stDraw.xMorphRatio = 1.0f / SDL_clamp(C_xSoftShare * sqrtf(xHalf), 0.01f, C_xSoftMax);
            GLM_gs_bReadsDepth = 1;
        }
        /* most follow one that looks the same */
        if ( !bLast || memcmp(&stDraw, &stLast, sizeof(stDraw)) != 0 )
        {
            if ( *_p_lNbDraws == C_lMaxDraws - 1 )
            {
                GLM_fn_vSayFull();
                continue;
            }
            stLast = stDraw;
            bLast = 1;
            memcpy(&d_stOut[(*_p_lNbDraws)++], &stDraw, sizeof(stDraw));
        }
        GLM_fn_vMakeQuad(a6_stCorner, (const float (*)[3])a4_a3_xCamera, s_a4_a2_xUV, (uint32_t)(*_p_lNbDraws - 1));
        /* a tint is over all: nearer than the near plane */
        p_stFirst = GLM_fn_p_stNewBlended(bScreen ? 1.0f / _p_stView->a4_xScreen[2]
                                          : 0.25f / SDL_max(a4_a3_xCamera[0][2], SDL_max(a4_a3_xCamera[1][2], a4_a3_xCamera[2][2])) + stDraw.xDepthOffset, bNoZTest);
        p_stSecond = GLM_fn_p_stNewBlended(bScreen ? 1.0f / _p_stView->a4_xScreen[2]
                                           : 0.25f / SDL_max(a4_a3_xCamera[3][2], SDL_max(a4_a3_xCamera[2][2], a4_a3_xCamera[0][2])) + stDraw.xDepthOffset, bNoZTest);
        if ( p_stFirst != NULL ) memcpy(p_stFirst->a3_stCorner, &a6_stCorner[0], sizeof(p_stFirst->a3_stCorner));
        if ( p_stSecond != NULL ) memcpy(p_stSecond->a3_stCorner, &a6_stCorner[3], sizeof(p_stSecond->a3_stCorner));
    }
    return _lSprite;
}

/* the sky, a picture over the screen behind all else */
static void GLM_fn_vAddSky(GLM_tdstFrame *_p_stData, const SCT_tdstSceneSky *_p_stSky, const GLM_tdstView *_p_stView,
                           const struct GLD_tdstViewportAttributes_ *_p_stVpt, long *_p_lNbDraws)
{
    GLM_tdstDraw *d_stOut = (GLM_tdstDraw *)(_p_stData->p_ucMapped + C_ulDrawOffset);
    GLM_tdstCorner a6_stCorner[6];
    float a4_a3_xCamera[4][3], a4_a2_xUV[4][2];
    GLM_tdstDraw stDraw;
    long i;

    memset(&stDraw, 0, sizeof(stDraw));
    GLM_gs_bSky = _p_stSky->bSky && *_p_lNbDraws < C_lMaxDraws - 1;
    if ( !GLM_gs_bSky )
    {
        return;
    }
    for ( i = 0 ; i < 4 ; i++ )
    {
        long bRight = i == 1 || i == 2, bBottom = i >= 2;

        GLM_fn_vPixelToCamera(a4_a3_xCamera[i], (float)(bRight ? _p_stVpt->dwClipRightInPix : _p_stVpt->dwClipLeftInPix),
                              (float)(bBottom ? _p_stVpt->dwClipBottomInPix : _p_stVpt->dwClipTopInPix), C_xSkyDistance, _p_stView);
        a4_a2_xUV[i][0] = _p_stSky->a2_xUV[0] + (bRight ? 1.0f : 0.0f);
        a4_a2_xUV[i][1] = _p_stSky->a2_xUV[1] + (bBottom ? 1.0f : 0.0f);
    }
    GLM_fn_vMakePicture(&stDraw, _p_stData, &_p_stSky->stMaterial);
    stDraw.a4_xColorsAdd[3] = _p_stSky->xFog * (255.0f / 512.0f);
    if ( _p_stSky->bFog && !(_p_stSky->stMaterial.ulFlags & GLI_C_ulSceneNoFog) )
    {
        /* one share of it everywhere */
        stDraw.ulFlags |= C_ulFog;
        stDraw.a4_xFog[3] = _p_stSky->xFog;
        stDraw.ulFogColor = GLM_fn_ulFogColor(&_p_stSky->stFogColor);
    }
    GLM_fn_vMakeQuad(a6_stCorner, (const float (*)[3])a4_a3_xCamera, (const float (*)[2])a4_a2_xUV, (uint32_t)*_p_lNbDraws);
    memcpy(&d_stOut[(*_p_lNbDraws)++], &stDraw, sizeof(stDraw));
    memcpy(_p_stData->p_ucMapped + GLM_gs_ulCornerOffset + 3 * C_lMaxBlended * sizeof(GLM_tdstCorner), a6_stCorner, sizeof(a6_stCorner));
}

static VkCullModeFlags GLM_fn_ulCullMode(long _lCull)
{
    return _lCull == GLI_C_lHwCullNegative ? VK_CULL_MODE_BACK_BIT : _lCull == GLI_C_lHwCullPositive ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE;
}

/* the records of the scene's elements into the frame's buffer, the opaque ones' draws into GLM_gs_a_stCall */
static long GLM_fn_lCollect(GLM_tdstFrame *_p_stData, const SCT_tdstScene *_p_stScene, const GLM_tdstView *_p_stView,
                            struct GLD_tdstViewportAttributes_ *_p_stVpt)
{
    static ISI_tdstColor s_a_stColor[C_lMaxPoints];
    static float s_a_a3_xCamera[C_lMaxPoints][3];       /* the object's points, when it has blended elements */
    static const uint32_t s_ulInFront = C_ulInFrontBits;
    GLM_tdstDraw *d_stOut = (GLM_tdstDraw *)(_p_stData->p_ucMapped + C_ulDrawOffset);
    unsigned char *d_ucColor = _p_stData->p_ucMapped + GLM_gs_ulColorOffset;
    float a4_a3_xPlane[4][3], xInFront;
    GLI_tdstHwMatrix stCamera;
    GLM_tdstDraw stDraw;
    long lObject, lElement, lNbCalls = 0, lNbDraws = 0, lSprite = 0, lNbLights = 0;
    size_t ulNbColors = 0;

    GLM_gs_lNbBlended = 0;
    memcpy(&xInFront, &s_ulInFront, sizeof(xInFront));
    GLM_fn_vMakePlanes(a4_a3_xPlane, _p_stView, _p_stVpt);
    GLI_fn_vHwMatrixOfPosition(&stCamera, (POS_tdstCompletePosition *)&_p_stScene->stCamera);
    GLM_fn_vWriteLights(_p_stData, _p_stScene, &stCamera);
    GLM_fn_vFindGlows(_p_stScene, &stCamera, (const float (*)[3])a4_a3_xPlane);
    GLM_fn_vGatherBounce(_p_stScene);
    GLM_fn_vWriteGlows((GLM_tdstGlows *)(_p_stData->p_ucMapped + C_ulGlowOffset));
    GLM_fn_vChooseShadows(_p_stScene, &stCamera, (const float (*)[3])a4_a3_xPlane,
                          _p_stView->a4_xProjection, _p_stView->a4_xScreen);
    GLM_fn_vAddSky(_p_stData, &_p_stScene->stSky, _p_stView, _p_stVpt, &lNbDraws);
    for ( lObject = 0 ; lObject < _p_stScene->lNbObjects ; lObject++ )
    {
        const SCT_tdstSceneObject *p_stObject = &_p_stScene->d_stObject[lObject];
        const SCT_tdstSceneSector *p_stSector = p_stObject->lSector >= 0 ? &_p_stScene->d_stSector[p_stObject->lSector] : NULL;
        const SCT_tdstSceneElement *d_stElement = &_p_stScene->d_stElement[p_stObject->lFirstElement];
        GEO_tdstColor stAmbient;
        float a4_xSphere[4];
        long bPrepared = 0, bMorph = 0, bPoints = 0, bSeen;
        uint32_t ulObjectFlags = 0, ulShadows = 0, ulOwnShadows;

        if ( lSprite < _p_stScene->lNbSprites && _p_stScene->d_stSprite[lSprite].lObject == lObject )
        {
            lSprite = GLM_fn_lAddSprites(_p_stData, _p_stScene, _p_stView, _p_stVpt, lSprite, lObject, &lNbDraws);
        }
        /* a mirror's surface is sent with the mirror's view only */
        if ( (p_stObject->ulFlags & SCT_C_ulSceneMirror) || p_stObject->p_stGeo->xNbPoints > C_lMaxPoints )
        {
            continue;
        }
        for ( lElement = 0 ; lElement < p_stObject->lNbElements ; lElement++ )
        {
            bMorph |= d_stElement[lElement].hHwEnd != NULL;
        }
        ulOwnShadows = GLM_fn_ulShadowsOf(p_stObject);
        GLM_fn_vObjectToCamera(stDraw.a12_xCamera, p_stObject, &stCamera, _p_stVpt);
        bSeen = GLM_fn_bSeen(p_stObject, stDraw.a12_xCamera, (const float (*)[3])a4_a3_xPlane, a4_xSphere) || bMorph;
        if ( !bSeen && ulOwnShadows == 0 )        /* its shadow may be in sight */
        {
            continue;
        }
        for ( lElement = 0 ; lElement < p_stObject->lNbElements ; lElement++ )
        {
            const SCT_tdstSceneElement *p_stElement = &d_stElement[lElement];
            const GLI_tdstSceneMaterial *p_stMaterial = &p_stElement->stMaterial;
            GLM_tdstDrawCall *p_stCall = &GLM_gs_a_stCall[lNbCalls];
            GLI_tdstVKElement stEnd;
            GEO_tdstColor stMul, stAdd;
            long bBlended = (p_stMaterial->ulFlags & GLI_C_ulSceneBlended) != 0;

            if ( !bSeen && bBlended )
            {
                continue;
            }
            if ( bBlended ? p_stObject->p_stGeo->d_xListOfElementsTypes[p_stElement->wIndex] != GEO_C_xElementIndexedTriangles
                          : !GLI_VK_fn_bGetElement(p_stElement->hHwElement, &p_stCall->stElement) )
            {
                continue;
            }
            if ( lNbDraws == C_lMaxDraws - 1 )
            {
                GLM_fn_vSayFull();
                return lNbCalls;
            }
            if ( !bPrepared )
            {
                /* what all its elements share */
                size_t ulNbPoints = (size_t)p_stObject->p_stGeo->xNbPoints;

                bPrepared = 1;
                if ( bMorph )
                {
                    a4_xSphere[3] = 0.0f;       /* the start's only */
                }
                ulShadows = GLM_fn_ulShadowsOn(p_stObject, a4_xSphere);
                stDraw.ulFirstLight = (uint32_t)lNbLights;
                stDraw.ulNbLights = (uint32_t)GLM_fn_lListLights(&stAmbient, _p_stData, lNbLights, _p_stScene, p_stObject, &stCamera, a4_xSphere);
                lNbLights += (long)stDraw.ulNbLights;
                GLM_fn_vBounceOn(stDraw.a12_xBounce, _p_stScene, p_stObject, &stCamera);
                if ( GLM_fn_bGlowsOn(a4_xSphere) )
                {
                    ulObjectFlags |= C_ulGlow;
                }
                stDraw.ulFogColor = 0;
                memset(stDraw.a4_xFog, 0, sizeof(stDraw.a4_xFog));
                if ( p_stSector != NULL && p_stSector->bFog )
                {
                    ulObjectFlags |= GLM_fn_ulMakeFog(&stDraw, &p_stSector->stFog);
                }
                if ( p_stObject->ulFlags & SCT_C_ulSceneWave )
                {
                    ulObjectFlags |= C_ulWave;
                }
                stDraw.ulFirstColor = 0;
                if ( (ulNbColors + ulNbPoints) * sizeof(ISI_tdstColor) <= C_ulColorBytes && SCT_fn_bGetSceneStartColors(p_stObject, s_a_stColor) )
                {
                    if ( p_stObject->ulFlags & SCT_C_ulSceneWaveColors )
                    {
                        GLM_fn_vWaveColors(s_a_stColor, p_stObject->p_stGeo);
                    }
                    memcpy(d_ucColor + ulNbColors * sizeof(ISI_tdstColor), s_a_stColor, ulNbPoints * sizeof(ISI_tdstColor));
                    ulObjectFlags |= C_ulStartColors;
                    stDraw.ulFirstColor = (uint32_t)(2 * ulNbColors);
                    ulNbColors += ulNbPoints;
                }
            }
            GLI_fn_vGetSceneMaterialColors(p_stMaterial, &stAmbient, &stMul, &stAdd);
            memcpy(stDraw.a4_xColorsMul, &stMul, sizeof(stDraw.a4_xColorsMul));
            memcpy(stDraw.a4_xColorsAdd, &stAdd, sizeof(stDraw.a4_xColorsAdd));
            stDraw.a4_xUV[0] = p_stMaterial->a2_xAddUV[0];
            stDraw.a4_xUV[1] = p_stMaterial->a2_xAddUV[1];
            stDraw.a4_xUV[2] = p_stMaterial->a2_xScaleUV[0];
            stDraw.a4_xUV[3] = p_stMaterial->a2_xScaleUV[1];
            stDraw.xDepthOffset = (p_stMaterial->ulFlags & GLI_C_ulSceneInFront) ? xInFront : 0.0f;
            stDraw.ulFlags = ulObjectFlags | GLM_fn_ulMaterialFlags(_p_stData, p_stMaterial, &stDraw.ulTexture);
            if ( p_stMaterial->ulFlags & GLI_C_ulSceneNoFog ) stDraw.ulFlags &= ~(uint32_t)C_ulFog;
            if ( (p_stMaterial->ulFlags & (GLI_C_ulSceneAdditive | GLI_C_ulSceneUnlit)) || (stMul.xR <= 0.0f && stMul.xG <= 0.0f && stMul.xB <= 0.0f) )
            {
                stDraw.ulFlags &= ~(uint32_t)C_ulGlow;      /* no light changes it */
            }
            if ( (bBlended && (stDraw.ulFlags & C_ulAdditive))
                 || (bSeen && (stDraw.ulFlags & (C_ulMetal | C_ulWet)) && (stDraw.ulNbLights != 0 || (stDraw.ulFlags & C_ulGlow))) )
            {
                GLM_gs_bAboveWhite = 1;
            }
            if ( bBlended )
            {
                long i, k;

                for ( i = 0 ; i < p_stObject->p_stGeo->xNbPoints && !bPoints ; i++ )
                {
                    const MTH3D_tdstVector *p_stPoint = &p_stObject->p_stGeo->d_stListOfPoints[i];

                    for ( k = 0 ; k < 3 ; k++ )
                    {
                        s_a_a3_xCamera[i][k] = stDraw.a12_xCamera[4 * k] * p_stPoint->xX + stDraw.a12_xCamera[4 * k + 1] * p_stPoint->xY
                                               + stDraw.a12_xCamera[4 * k + 2] * p_stPoint->xZ + stDraw.a12_xCamera[4 * k + 3];
                    }
                }
                bPoints = 1;
                stDraw.xMorphRatio = 0.0f;      /* a morph's copy has its points moved already */
                if ( (stDraw.ulFlags & C_ulTexture) && stDraw.xDepthOffset == 0.0f && !(p_stMaterial->ulFlags & GLI_C_ulSceneNoZTest) && GLM_fn_bWater()
                     && ((const GLI_tdstVKTexture *)p_stMaterial->p_stTexture->p_stSpecParam)->lSurface == C_lVKSurfaceWater )
                {
                    stDraw.ulFlags |= C_ulWater;
                    GLM_gs_bReadsDepth = 1;
                }
                GLM_fn_vAddBlended(p_stObject->p_stGeo, (const GEO_tdstElementIndexedTriangles *)p_stObject->p_stGeo->d_stListOfElements[p_stElement->wIndex],
                                   (const float (*)[3])s_a_a3_xCamera, _p_stView, p_stMaterial->lCull, stDraw.xDepthOffset, (uint32_t)lNbDraws,
                                   (p_stMaterial->ulFlags & GLI_C_ulSceneNoZTest) != 0);
                memcpy(&d_stOut[lNbDraws++], &stDraw, sizeof(stDraw));
                continue;
            }
            p_stCall->hEndBuffer = p_stCall->stElement.hBuffer;
            p_stCall->ulEndOffset = p_stCall->stElement.ulVertexOffset;
            stDraw.xMorphRatio = 0.0f;
            if ( p_stElement->hHwEnd != NULL && GLI_VK_fn_bGetElement(p_stElement->hHwEnd, &stEnd)
                 && stEnd.ulNbVertices == p_stCall->stElement.ulNbVertices )
            {
                p_stCall->hEndBuffer = stEnd.hBuffer;
                p_stCall->ulEndOffset = stEnd.ulVertexOffset;
                stDraw.xMorphRatio = p_stElement->xRatio;
                stDraw.ulFlags |= C_ulMorph;
            }
            memcpy(&d_stOut[lNbDraws], &stDraw, sizeof(stDraw));    /* mapped: written, never read */
            p_stCall->xKey = a4_xSphere[0] * a4_xSphere[0] + a4_xSphere[1] * a4_xSphere[1] + a4_xSphere[2] * a4_xSphere[2];
            p_stCall->ulIndex = (uint32_t)lNbDraws++;
            p_stCall->ucPipeline = (unsigned char)(((stDraw.ulFlags & C_ulTexture) != 0 && (stDraw.ulFlags & (C_ulColourKey | C_ulAlphaTest)) != 0 ? C_lCutOut : C_lOpaque) + ((stDraw.ulFlags & C_ulGlow) ? C_lGlow : 0));
            p_stCall->bNoZTest = (p_stMaterial->ulFlags & GLI_C_ulSceneNoZTest) != 0;
            p_stCall->bNoZWrite = (p_stMaterial->ulFlags & GLI_C_ulSceneNoZWrite) != 0;
            p_stCall->bLate = p_stCall->bNoZTest || p_stCall->bNoZWrite;
            p_stCall->ucCull = (unsigned char)p_stMaterial->lCull;
            p_stCall->ulShadows = ulShadows;
            if ( ulOwnShadows != 0 && !p_stCall->bLate )
            {
                GLM_fn_vAddShadowDraw(ulOwnShadows, &p_stCall->stElement, p_stCall->hEndBuffer, p_stCall->ulEndOffset, p_stCall->ulIndex, p_stCall->ucPipeline & C_lCutOut);
            }
            if ( bSeen && !p_stCall->bLate )
            {
                GLM_fn_vAddMoved(p_stObject, p_stElement, stDraw.a12_xCamera, &p_stCall->stElement, p_stCall->hEndBuffer, p_stCall->ulEndOffset, p_stCall->ulIndex,
                                 GLM_fn_ulCullMode(p_stCall->ucCull));
            }
            lNbCalls += bSeen;
        }
    }
    GLM_fn_lAddSprites(_p_stData, _p_stScene, _p_stView, _p_stVpt, lSprite, -1, &lNbDraws);
    return lNbCalls;
}

/* front to back, those with holes after the others (the depth is not known before their shader), those
   over all drawn before and those that leave no depth last and in the feed's order */
static int SDLCALL GLM_fn_iCompareCalls(const void *_p_vA, const void *_p_vB)
{
    const GLM_tdstDrawCall *p_stA = (const GLM_tdstDrawCall *)_p_vA, *p_stB = (const GLM_tdstDrawCall *)_p_vB;

    if ( p_stA->bLate != p_stB->bLate )
    {
        return (int)p_stA->bLate - (int)p_stB->bLate;
    }
    if ( !p_stA->bLate )
    {
        if ( ((p_stA->ucPipeline ^ p_stB->ucPipeline) & C_lCutOut) != 0 )
        {
            return (int)(p_stA->ucPipeline & C_lCutOut) - (int)(p_stB->ucPipeline & C_lCutOut);
        }
        if ( p_stA->xKey != p_stB->xKey )
        {
            return p_stA->xKey < p_stB->xKey ? -1 : 1;
        }
    }
    return p_stA->ulIndex < p_stB->ulIndex ? -1 : p_stA->ulIndex > p_stB->ulIndex;
}

/*----------------------------------------------------------------------------------------*/
/* The pass                                                                                */
/*----------------------------------------------------------------------------------------*/
static void GLM_fn_vRecordBlended(VkCommandBuffer _hCommands, const GLM_tdstFrame *_p_stData)
{
    long lFirst = 0, lEnd;

    if ( GLM_gs_lNbBlended == 0 )
    {
        return;
    }
    M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_a_hPipeline[C_lBlended]);
    M_VK(CmdBindVertexBuffers)(_hCommands, 0, 1, &_p_stData->hBuffer, &GLM_gs_ulCornerOffset);
    M_VK(CmdSetCullMode)(_hCommands, VK_CULL_MODE_NONE);
    M_VK(CmdSetDepthWriteEnable)(_hCommands, VK_FALSE);
    while ( lFirst < GLM_gs_lNbBlended )
    {
        uint32_t bNoZTest = GLM_gs_a_stBlended[C_lMaxBlended - 1 - (uint32_t)GLM_gs_a_ulBlendedKey[lFirst]].bNoZTest;

        for ( lEnd = lFirst + 1 ; lEnd < GLM_gs_lNbBlended ; lEnd++ )
        {
            if ( GLM_gs_a_stBlended[C_lMaxBlended - 1 - (uint32_t)GLM_gs_a_ulBlendedKey[lEnd]].bNoZTest != bNoZTest )
            {
                break;
            }
        }
        M_VK(CmdSetDepthTestEnable)(_hCommands, bNoZTest ? VK_FALSE : VK_TRUE);
        M_VK(CmdDraw)(_hCommands, (uint32_t)(3 * (lEnd - lFirst)), 1, (uint32_t)(3 * lFirst), 0);
        lFirst = lEnd;
    }
}

/* after the opaque ones: only where nothing covers it */
static void GLM_fn_vRecordSky(VkCommandBuffer _hCommands, const GLM_tdstFrame *_p_stData, const SCT_tdstScene *_p_stScene)
{
    if ( !GLM_gs_bSky )
    {
        return;
    }
    M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          GLM_gs_a_hPipeline[(_p_stScene->stSky.stMaterial.ulFlags & GLI_C_ulSceneBlended) ? C_lBlended : C_lSky]);
    M_VK(CmdBindVertexBuffers)(_hCommands, 0, 1, &_p_stData->hBuffer, &GLM_gs_ulCornerOffset);
    M_VK(CmdSetCullMode)(_hCommands, VK_CULL_MODE_NONE);
    M_VK(CmdSetDepthTestEnable)(_hCommands, VK_TRUE);
    M_VK(CmdSetDepthWriteEnable)(_hCommands, VK_FALSE);
    M_VK(CmdDraw)(_hCommands, 6, 1, 3 * C_lMaxBlended, 0);
}

static void GLM_fn_vDrawCall(VkCommandBuffer _hCommands, const GLM_tdstDrawCall *_p_stCall)
{
    VkBuffer a2_hBuffer[2];
    VkDeviceSize a2_ulOffset[2];

    a2_hBuffer[0] = _p_stCall->stElement.hBuffer;
    a2_hBuffer[1] = _p_stCall->hEndBuffer;
    a2_ulOffset[0] = _p_stCall->stElement.ulVertexOffset;
    a2_ulOffset[1] = _p_stCall->ulEndOffset;
    M_VK(CmdBindVertexBuffers)(_hCommands, 0, 2, a2_hBuffer, a2_ulOffset);
    M_VK(CmdBindIndexBuffer)(_hCommands, _p_stCall->stElement.hBuffer, _p_stCall->stElement.ulIndexOffset, VK_INDEX_TYPE_UINT16);
    M_VK(CmdDrawIndexed)(_hCommands, _p_stCall->stElement.ulNbIndices, 1, 0, 0, _p_stCall->ulIndex);
}

/* the shadows over the opaque triangles: those they may reach once more, each in its part of the screen */
static void GLM_fn_vRecordShade(const GLI_tdstVKHandOver *_p_stFrame)
{
    VkCommandBuffer hCommands = _p_stFrame->hCommands;
    const VkRect2D *p_stClip = &_p_stFrame->stClipWindow;
    long lCall, bBound = 0;
    long lShadow;

    for ( lShadow = 0 ; lShadow < GLM_fn_lGetNbShadows() ; lShadow++ )
    {
        const VkRect2D *p_stPart = GLM_fn_p_stGetShadowPart(lShadow);
        float xX = _p_stFrame->stViewport.width / _p_stFrame->xScreenWidth, xY = _p_stFrame->stViewport.height / _p_stFrame->xScreenHeight;
        int32_t lLeft = (int32_t)(_p_stFrame->stViewport.x + (float)p_stPart->offset.x * xX);
        int32_t lTop = (int32_t)(_p_stFrame->stViewport.y + (float)p_stPart->offset.y * xY);
        int32_t lRight = (int32_t)(_p_stFrame->stViewport.x + ((float)p_stPart->offset.x + (float)p_stPart->extent.width) * xX + 1.0f);
        int32_t lBottom = (int32_t)(_p_stFrame->stViewport.y + ((float)p_stPart->offset.y + (float)p_stPart->extent.height) * xY + 1.0f);
        VkRect2D stScissor;

        lLeft = SDL_max(lLeft, p_stClip->offset.x);
        lTop = SDL_max(lTop, p_stClip->offset.y);
        lRight = SDL_min(lRight, p_stClip->offset.x + (int32_t)p_stClip->extent.width);
        lBottom = SDL_min(lBottom, p_stClip->offset.y + (int32_t)p_stClip->extent.height);
        if ( lRight <= lLeft || lBottom <= lTop || GLM_fn_p_stGetShadow(lShadow)->xShare <= 0.0f )
        {
            continue;
        }
        if ( !bBound )
        {
            bBound = 1;
            M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_a_hPipeline[C_lShade]);
            M_VK(CmdSetDepthTestEnable)(hCommands, VK_TRUE);
            M_VK(CmdSetDepthWriteEnable)(hCommands, VK_FALSE);
        }
        stScissor.offset.x = lLeft;
        stScissor.offset.y = lTop;
        stScissor.extent.width = (uint32_t)(lRight - lLeft);
        stScissor.extent.height = (uint32_t)(lBottom - lTop);
        M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
        M_VK(CmdPushConstants)(hCommands, GLM_gs_hLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(GLM_tdstShadow),
                               GLM_fn_p_stGetShadow(lShadow));
        for ( lCall = 0 ; lCall < GLM_gs_lNbEarly ; lCall++ )
        {
            if ( GLM_gs_a_stCall[lCall].ulShadows & (1u << lShadow) )
            {
                M_VK(CmdSetCullMode)(hCommands, GLM_fn_ulCullMode(GLM_gs_a_stCall[lCall].ucCull));
                GLM_fn_vDrawCall(hCommands, &GLM_gs_a_stCall[lCall]);
            }
        }
    }
    if ( bBound )
    {
        M_VK(CmdSetScissor)(hCommands, 0, 1, p_stClip);
    }
}

static void GLM_fn_vRecordCalls(VkCommandBuffer _hCommands, long _lFirst, long _lNbCalls)
{
    long lCall, lPipeline = -1, lCull = -1, lZTest = -1, lZWrite = -1;

    for ( lCall = _lFirst ; lCall < _lNbCalls ; lCall++ )
    {
        const GLM_tdstDrawCall *p_stCall = &GLM_gs_a_stCall[lCall];

        if ( lPipeline != p_stCall->ucPipeline )
        {
            lPipeline = p_stCall->ucPipeline;
            M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_a_hPipeline[lPipeline]);
        }
        if ( lCull != p_stCall->ucCull )
        {
            lCull = p_stCall->ucCull;
            M_VK(CmdSetCullMode)(_hCommands, GLM_fn_ulCullMode(lCull));
        }
        if ( lZTest != !p_stCall->bNoZTest || lZWrite != !p_stCall->bNoZWrite )
        {
            lZTest = !p_stCall->bNoZTest;
            lZWrite = !p_stCall->bNoZWrite;
            M_VK(CmdSetDepthTestEnable)(_hCommands, lZTest ? VK_TRUE : VK_FALSE);
            M_VK(CmdSetDepthWriteEnable)(_hCommands, lZWrite ? VK_TRUE : VK_FALSE);
        }
        GLM_fn_vDrawCall(_hCommands, p_stCall);
    }
}

/* the pause menu's background is under the world: the driver's target as it is */
static long GLM_fn_bIsBehindWanted(const GLI_tdstVKHandOver *_p_stFrame)
{
    return !_p_stFrame->bClear;
}

static void GLM_fn_vRecordBehindPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    VkImageCopy stCopy;

    GLI_fn_vVKImageBarrier(_p_stFrame->hCommands, _p_stFrame->hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                           VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    memset(&stCopy, 0, sizeof(stCopy));
    stCopy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.srcSubresource.layerCount = 1;
    stCopy.dstSubresource = stCopy.srcSubresource;
    stCopy.extent.width = _p_stFrame->stExtent.width;
    stCopy.extent.height = _p_stFrame->stExtent.height;
    stCopy.extent.depth = 1;
    M_VK(CmdCopyImage)(_p_stFrame->hCommands, _p_stFrame->hTargetImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       GLM_fn_hGetImage(GLM_C_lImageBehind), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stCopy);
    GLI_fn_vVKImageBarrier(_p_stFrame->hCommands, _p_stFrame->hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                           VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

/* the picture behind the world into the scene's image, as a rendering of its own without the depth: in one rendering with
   blended triangles right after it NVIDIA's driver (MX130) lost the device, where Modern came on in the pause menu */
static void GLM_fn_vRecordBehind(const GLI_tdstVKHandOver *_p_stFrame, long _lImage)
{
    VkCommandBuffer hCommands = _p_stFrame->hCommands;
    VkRenderingAttachmentInfo stColor;
    VkRenderingInfo stInfo;

    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = GLM_fn_hGetView(_lImage);
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = _p_stFrame->stExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &_p_stFrame->stClipWindow);
    GLM_fn_vDrawImage(hCommands, GLM_C_lTargetScene, GLM_C_lImageBehind);
    M_VK(CmdEndRendering)(hCommands);
    GLI_fn_vVKImageBarrier(hCommands, GLM_fn_hGetImage(_lImage), VK_IMAGE_ASPECT_COLOR_BIT,
                           VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                           VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                           VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

/* all but the blended ones, then those: in one rendering, or in two where soft sprites read the depth */
static void GLM_fn_vRecordPartOfScene(const GLI_tdstVKHandOver *_p_stFrame, long _bFirst, long _bLast)
{
    const GLM_tdstFrame *p_stData = &GLM_gs_a_stFrame[_p_stFrame->lFrame];
    VkCommandBuffer hCommands = _p_stFrame->hCommands;
    VkRenderingAttachmentInfo stColor, stDepth;
    VkRenderingInfo stInfo;

    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = GLM_fn_hGetView(GLM_C_lImageScene);
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = _bFirst ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memcpy(stColor.clearValue.color.float32, _p_stFrame->a4_xClearColor, sizeof(_p_stFrame->a4_xClearColor));
    if ( _p_stFrame->eSamples != VK_SAMPLE_COUNT_1_BIT )
    {
        stColor.imageView = GLM_fn_hGetView(GLM_C_lImageSceneMulti);
        if ( _bLast )
        {
            stColor.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            stColor.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            stColor.resolveImageView = GLM_fn_hGetView(GLM_C_lImageScene);
            stColor.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
    }
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stDepth.imageView = GLM_fn_hGetView(GLM_C_lImageDepth);
    stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    stDepth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    stDepth.storeOp = _bLast && !GLM_fn_bIsLastWanted(_p_stFrame) ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
    if ( !_bFirst )
    {
        stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;      /* read by the sprites too */
        stDepth.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        stDepth.storeOp = VK_ATTACHMENT_STORE_OP_NONE;
    }
    else if ( !_bLast && _p_stFrame->eSamples != VK_SAMPLE_COUNT_1_BIT )
    {
        stDepth.resolveMode = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
        stDepth.resolveImageView = GLM_fn_hGetView(GLM_C_lImageDepthOne);
        stDepth.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    }
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = _p_stFrame->stExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    stInfo.pDepthAttachment = &stDepth;
    if ( _bFirst && GLM_fn_bIsBehindWanted(_p_stFrame) )
    {
        GLM_fn_vRecordBehind(_p_stFrame, _p_stFrame->eSamples != VK_SAMPLE_COUNT_1_BIT ? GLM_C_lImageSceneMulti : GLM_C_lImageScene);
        stColor.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    }
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &_p_stFrame->stClipWindow);
    M_VK(CmdSetViewport)(hCommands, 0, 1, &_p_stFrame->stViewport);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_hLayout, 0, 1, &p_stData->hSet, 0, NULL);
    if ( _bFirst )
    {
        GLM_fn_vRecordCalls(hCommands, 0, GLM_gs_lNbEarly);
        GLM_fn_vRecordShade(_p_stFrame);
        GLM_fn_vRecordSky(hCommands, p_stData, SCT_fn_p_stGetScene());
        GLM_fn_vRecordCalls(hCommands, GLM_gs_lNbEarly, GLM_gs_lNbCalls);
    }
    if ( _bLast )
    {
        GLM_fn_vRecordBlended(hCommands, p_stData);
    }
    M_VK(CmdEndRendering)(hCommands);
}

static long GLM_fn_bIsBlendedWanted(const GLI_tdstVKHandOver *_p_stFrame)
{
    (void)_p_stFrame;
    return GLM_gs_bReadsDepth;
}

static void GLM_fn_vRecordScenePass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordPartOfScene(_p_stFrame, 1, !GLM_gs_bReadsDepth);
}

static void GLM_fn_vRecordBlendedPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordPartOfScene(_p_stFrame, 0, 1);
}

static long GLM_fn_bIsBloomWanted(const GLI_tdstVKHandOver *_p_stFrame)
{
    (void)_p_stFrame;
    return GLM_fn_bBlooms() && GLM_gs_bAboveWhite && !GLM_fn_bShowsMap();
}

/* the finished picture into the driver's target, where the driver goes on */
static void GLM_fn_vRecordOutputPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    VkRenderingAttachmentInfo stColor;
    VkRenderingInfo stInfo;
    long bBloom = GLM_fn_bIsBloomWanted(_p_stFrame);

    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = _p_stFrame->hColorView;
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = _p_stFrame->bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memcpy(stColor.clearValue.color.float32, _p_stFrame->a4_xClearColor, sizeof(_p_stFrame->a4_xClearColor));
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = _p_stFrame->stExtent;    /* the clear goes beyond the clip window (the scissor) */
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    M_VK(CmdBeginRendering)(_p_stFrame->hCommands, &stInfo);
    M_VK(CmdSetScissor)(_p_stFrame->hCommands, 0, 1, &_p_stFrame->stClipWindow);
    if ( GLM_fn_bIsLastWanted(_p_stFrame) && GLM_fn_lShowsMotion() != 0 )
    {
        GLM_fn_vDrawOverThird(_p_stFrame->hCommands, GLM_C_lTargetShow, GLM_C_lImageScene, GLM_C_lImageMotion, GLM_C_lImageLast, _p_stFrame->stExtent,
                              (float)GLM_fn_lShowsMotion(), 0.0f);
    }
    else if ( !GLM_fn_bShowsMap() && (bBloom || GLM_fn_bTones()) )
    {
        GLM_fn_vDrawOver(_p_stFrame->hCommands, GLM_C_lTargetTone, GLM_C_lImageScene, bBloom ? GLM_C_lImageBloom : -1,
                         _p_stFrame->stExtent, bBloom ? GLM_C_xBloom : 0.0f, GLM_fn_bTones() ? 1.0f : 0.0f);
    }
    else
    {
        GLM_fn_vDrawImage(_p_stFrame->hCommands, GLM_C_lTargetDriver, GLM_fn_bShowsMap() ? GLM_C_lImageShadow : GLM_C_lImageScene);
    }
    M_VK(CmdEndRendering)(_p_stFrame->hCommands);
}

static long GLM_fn_bIsShadowWanted(const GLI_tdstVKHandOver *_p_stFrame)
{
    (void)_p_stFrame;
    return GLM_fn_bHasShadows() || GLM_fn_bShowsMap();
}

static void GLM_fn_vRecordShadowPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordShadows(_p_stFrame->hCommands, GLM_gs_a_stFrame[_p_stFrame->lFrame].hSet);
}

static void GLM_fn_vRecordGlowPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordGlows(_p_stFrame->hCommands, GLM_gs_hLayout, GLM_gs_a_stFrame[_p_stFrame->lFrame].hSet);
}

static void GLM_fn_vRecordMotionPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordMotion(_p_stFrame, GLM_gs_hLayout, GLM_gs_a_stFrame[_p_stFrame->lFrame].hSet);
}

static void GLM_fn_vRecordBloomPass(const GLI_tdstVKHandOver *_p_stFrame)
{
    GLM_fn_vRecordBloom(_p_stFrame->hCommands);
}

#define C_ulBit(l)      (1u << (l))
#define C_ulScene       (C_ulBit(GLM_C_lImageSceneMulti) | C_ulBit(GLM_C_lImageScene))
#define C_ulLights      (C_ulBit(GLM_C_lImageShadow) | C_ulBit(GLM_C_lImageGlow) | C_ulBit(GLM_C_lImageGlowWay))
#define C_ulMotions     (C_ulBit(GLM_C_lImageMotion) | C_ulBit(GLM_C_lImageLast))
#define C_ulDepths      (C_ulBit(GLM_C_lImageDepth) | C_ulBit(GLM_C_lImageDepthOne))

static const GLM_tdstPass GLM_gs_a_stPass[] =
{
    { "behind", 0, C_ulBit(GLM_C_lImageBehind), 0, 1, GLM_fn_bIsBehindWanted, GLM_fn_vRecordBehindPass },
    { "shadow", 0, C_ulBit(GLM_C_lImageShadow), 0, 0, GLM_fn_bIsShadowWanted, GLM_fn_vRecordShadowPass },
    { "glow", 0, C_ulBit(GLM_C_lImageGlow) | C_ulBit(GLM_C_lImageGlowWay), 0, 0, GLM_fn_bIsGlowWanted, GLM_fn_vRecordGlowPass },
    { "scene", C_ulBit(GLM_C_lImageBehind) | C_ulLights, C_ulScene | C_ulDepths, 0, 0, NULL, GLM_fn_vRecordScenePass },
    { "motion", C_ulBit(GLM_C_lImageDepth), C_ulBit(GLM_C_lImageMotion), 0, 0, GLM_fn_bIsLastWanted, GLM_fn_vRecordMotionPass },
    { "blended", C_ulLights | C_ulDepths, C_ulScene, C_ulScene, 0, GLM_fn_bIsBlendedWanted, GLM_fn_vRecordBlendedPass },
    { "bloom", C_ulBit(GLM_C_lImageScene), 0, 0, 0, GLM_fn_bIsBloomWanted, GLM_fn_vRecordBloomPass },    /* its own images: between its steps */
    { "output", C_ulBit(GLM_C_lImageScene) | C_ulBit(GLM_C_lImageShadow) | C_ulBit(GLM_C_lImageBloom) | C_ulMotions, 0, 0, 0, NULL, GLM_fn_vRecordOutputPass },
    { "last", C_ulBit(GLM_C_lImageScene), C_ulBit(GLM_C_lImageLast), 0, 0, GLM_fn_bIsLastWanted, GLM_fn_vRecordLast },
};

/* everything a frame like this needs, made once; nothing to do in the frames after it */
long GLM_fn_bMakeScene(const GLI_tdstVKHandOver *_p_stFrame)
{
    long bNew = GLM_fn_hGetShadowSampler() == VK_NULL_HANDLE;

    if ( GLM_gs_bFailed )
    {
        return 0;
    }
    if ( !GLM_fn_bMakeSets() || !GLM_fn_bMakePasses() || !GLM_fn_bMakeImages(_p_stFrame) || !GLM_fn_bMakePipelines(_p_stFrame)
         || !GLM_fn_bMakeShadows(GLM_gs_hSetLayout) || !GLM_fn_bMakeGlows(GLM_gs_hLayout)
         || !GLM_fn_bMakeMotion(_p_stFrame, GLM_gs_hLayout, C_eSceneColorFormat, C_eSceneDepthFormat) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliModern: the scene's passes could not be made");
        GLM_gs_bFailed = 1;
        GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityModern, 0);     /* the original's draws from the next frame on */
        return 0;
    }
    if ( bNew )
    {
        GLM_fn_vWriteShadowMap();
    }
    return 1;
}

long GLM_fn_bDrawScene(const GLI_tdstVKHandOver *_p_stFrame, struct GLD_tdstViewportAttributes_ *_p_stVpt)
{
    const SCT_tdstScene *p_stScene = SCT_fn_p_stGetScene();
    GLM_tdstFrame *p_stData = &GLM_gs_a_stFrame[_p_stFrame->lFrame];
    GLM_tdstView stView;

    if ( !GLM_fn_bMakeScene(_p_stFrame) )
    {
        return 0;
    }
    GLM_fn_vWriteSamplers(p_stData, _p_stFrame->lFirstSampler);
    GLM_fn_vMakeView(&stView, _p_stFrame, ((GLI_tdstSpecificAttributesFor3D *)_p_stVpt->p_vSpecificToXD)->p_stCam);
    memset(stView.a4_xUp, 0, sizeof(stView.a4_xUp));
    if ( p_stScene != NULL )
    {
        static const MTH3D_tdstVector s_stUp = { 0.0f, 0.0f, 1.0f }, s_stZero = { 0.0f, 0.0f, 0.0f };
        MTH3D_tdstVector stTop, stOrigin;

        POS_fn_vMulMatrixVertex(&stTop, (POS_tdstCompletePosition *)&p_stScene->stCamera, (MTH3D_tdstVector *)&s_stUp);
        POS_fn_vMulMatrixVertex(&stOrigin, (POS_tdstCompletePosition *)&p_stScene->stCamera, (MTH3D_tdstVector *)&s_stZero);
        stView.a4_xUp[0] = stTop.xX - stOrigin.xX;
        stView.a4_xUp[1] = stTop.xY - stOrigin.xY;
        stView.a4_xUp[2] = stTop.xZ - stOrigin.xZ;
    }
    memcpy(p_stData->p_ucMapped, &stView, sizeof(stView));
    GLM_gs_bReadsDepth = GLM_gs_bAboveWhite = 0;
    GLM_fn_vStartMotion(_p_stFrame, p_stScene, stView.a4_xProjection);
    GLM_gs_lNbCalls = p_stScene != NULL ? GLM_fn_lCollect(p_stData, p_stScene, &stView, _p_stVpt) : 0;
    SDL_qsort(GLM_gs_a_stCall, (size_t)GLM_gs_lNbCalls, sizeof(GLM_gs_a_stCall[0]), GLM_fn_iCompareCalls);
    if ( p_stScene != NULL )
    {
        GLM_fn_vWriteBlended(p_stData);
    }
    else
    {
        GLM_gs_lNbBlended = GLM_gs_bSky = 0;
    }
    GLM_gs_bReadsDepth = GLM_gs_bReadsDepth && GLM_gs_lNbBlended != 0;
    if ( GLM_gs_bReadsDepth || GLM_fn_bIsLastWanted(_p_stFrame) )
    {
        GLM_fn_vWriteDepth(_p_stFrame);
    }
    for ( GLM_gs_lNbEarly = 0 ; GLM_gs_lNbEarly < GLM_gs_lNbCalls && !GLM_gs_a_stCall[GLM_gs_lNbEarly].bLate ; GLM_gs_lNbEarly++ )
    {
    }
    GLM_fn_vRunPasses(_p_stFrame, GLM_gs_a_stPass, (long)(sizeof(GLM_gs_a_stPass) / sizeof(GLM_gs_a_stPass[0])));
    return 1;
}
