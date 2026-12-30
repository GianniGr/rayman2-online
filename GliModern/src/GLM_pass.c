/*
 ----------------------------------------------------------------------------------------
  GLM_pass.c : the modern renderer's images and its passes, one fixed list. A pass names the
  images it reads and writes; the barriers between them come from that. The driver's target is
  no image of the list: the driver waits for what was drawn into it before and after the passes.
 ----------------------------------------------------------------------------------------
 */
#include "GliDX6vf/GLI_DX6Constants.h"
#include "GLM_priv.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

/* SPIR-V of shaders/ (generated at build time, CMakeLists.txt) */
#include "GliModern/GLM_PassShaders.h"

typedef struct GLM_tdstImage_
{
    VkImage               hImage;
    VkDeviceMemory        hMemory;
    VkImageView           hView;
    VkDescriptorSet       hSet;             /* it alone, for GLM_fn_vDrawOver; none: never read */
    VkFormat              eFormat;
    VkExtent2D            stExtent;
    VkSampleCountFlagBits eSamples;
    VkImageLayout         eLayout;          /* what it was used for last */
    VkPipelineStageFlags2 ulStage;
    VkAccessFlags2        ulAccess;
} GLM_tdstImage;

static GLM_tdstImage         GLM_gs_a_stImage[GLM_C_lNbImages];
static VkDescriptorSetLayout GLM_gs_hImageSetLayout = VK_NULL_HANDLE;
static VkDescriptorPool      GLM_gs_hImagePool = VK_NULL_HANDLE;
static VkPipelineLayout      GLM_gs_hImageLayout = VK_NULL_HANDLE;
static VkSampler             GLM_gs_hImageSampler = VK_NULL_HANDLE;     /* in every set: between pixels, none beyond the edge */
static VkPipeline            GLM_gs_a_hImagePipeline[GLM_C_lNbTargets];
static VkFormat              GLM_gs_a_eTargetFormat[GLM_C_lNbTargets];
static VkSampleCountFlagBits GLM_gs_a_eTargetSamples[GLM_C_lNbTargets];

/* how a target is drawn over */
static const struct
{
    const uint32_t *p_ulFragment;
    size_t          ulSize;
    int32_t         lStep;          /* GLM_Bloom.frag's */
    long            bAdd;
} GLM_gs_a_stOver[GLM_C_lNbTargets] =
{
    { GLM_gs_a_ulImageFragment, sizeof(GLM_gs_a_ulImageFragment), 0, 0 },
    { GLM_gs_a_ulImageFragment, sizeof(GLM_gs_a_ulImageFragment), 0, 0 },
    { GLM_gs_a_ulToneFragment, sizeof(GLM_gs_a_ulToneFragment), 0, 0 },
    { GLM_gs_a_ulBloomFragment, sizeof(GLM_gs_a_ulBloomFragment), 0, 0 },
    { GLM_gs_a_ulBloomFragment, sizeof(GLM_gs_a_ulBloomFragment), 1, 0 },
    { GLM_gs_a_ulBloomFragment, sizeof(GLM_gs_a_ulBloomFragment), 2, 1 },
    { GLM_gs_a_ulBloomFragment, sizeof(GLM_gs_a_ulBloomFragment), 2, 0 },
    { GLM_gs_a_ulShowFragment, sizeof(GLM_gs_a_ulShowFragment), 0, 0 },
};

/* the passes' times (R2_VK_PASSTIMES=FILE): a line every C_lNbTimedFrames frames */
#define C_lNbTimedFrames    100
static FILE                 *GLM_gs_p_stTimes = NULL;
static long                  GLM_gs_bTimes = -1;            /* -1: not asked yet */
static VkQueryPool           GLM_gs_a_hTimes[C_lVKNbFrames];
static uint32_t              GLM_gs_a_ulTimed[C_lVKNbFrames];       /* the passes that ran, a bit each */
static double                GLM_gs_a_dTime[GLM_C_lMaxPasses];
static long                  GLM_gs_lNbTimed = 0;

/*----------------------------------------------------------------------------------------*/
/* The images                                                                              */
/*----------------------------------------------------------------------------------------*/
static void GLM_fn_vDropImage(GLM_tdstImage *_p_stImage)
{
    if ( _p_stImage->hSet != VK_NULL_HANDLE )
    {
        M_VK(FreeDescriptorSets)(GLI_g_hVKDevice, GLM_gs_hImagePool, 1, &_p_stImage->hSet);
    }
    M_VK(DestroyImageView)(GLI_g_hVKDevice, _p_stImage->hView, NULL);
    M_VK(DestroyImage)(GLI_g_hVKDevice, _p_stImage->hImage, NULL);
    M_VK(FreeMemory)(GLI_g_hVKDevice, _p_stImage->hMemory, NULL);
    memset(_p_stImage, 0, sizeof(*_p_stImage));
}

/* made again only where the driver's target changed, for which the driver waited for the device */
long GLM_fn_bMakeImage(long _lImage, VkFormat _eFormat, VkImageUsageFlags _ulUsage, VkExtent2D _stExtent, VkSampleCountFlagBits _eSamples)
{
    GLM_tdstImage *p_stImage = &GLM_gs_a_stImage[_lImage];
    VkImageAspectFlags ulAspect = (_ulUsage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;

    if ( p_stImage->hView != VK_NULL_HANDLE && p_stImage->eFormat == _eFormat && p_stImage->eSamples == _eSamples
         && p_stImage->stExtent.width == _stExtent.width && p_stImage->stExtent.height == _stExtent.height )
    {
        return 1;
    }
    GLM_fn_vDropImage(p_stImage);
    if ( !GLI_fn_bCreateVKImage(_eFormat, _ulUsage, ulAspect, (long)_stExtent.width, (long)_stExtent.height, 1, (long)_eSamples,
                                &p_stImage->hImage, &p_stImage->hMemory, &p_stImage->hView) )
    {
        return 0;
    }
    p_stImage->eFormat = _eFormat;
    p_stImage->stExtent = _stExtent;
    p_stImage->eSamples = _eSamples;
    p_stImage->eLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if ( _ulUsage & VK_IMAGE_USAGE_SAMPLED_BIT )
    {
        VkDescriptorSetAllocateInfo stAlloc;
        VkDescriptorImageInfo stInfo;
        VkWriteDescriptorSet stWrite;

        memset(&stAlloc, 0, sizeof(stAlloc));
        stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        stAlloc.descriptorPool = GLM_gs_hImagePool;
        stAlloc.descriptorSetCount = 1;
        stAlloc.pSetLayouts = &GLM_gs_hImageSetLayout;
        if ( M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &p_stImage->hSet) != VK_SUCCESS )
        {
            p_stImage->hSet = VK_NULL_HANDLE;
            return 0;
        }
        memset(&stInfo, 0, sizeof(stInfo));
        stInfo.imageView = p_stImage->hView;
        stInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = p_stImage->hSet;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        stWrite.pImageInfo = &stInfo;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
    }
    return 1;
}

VkImage GLM_fn_hGetImage(long _lImage)
{
    return GLM_gs_a_stImage[_lImage].hImage;
}

VkImageView GLM_fn_hGetView(long _lImage)
{
    return GLM_gs_a_stImage[_lImage].hView;
}

/* the barrier from an image's last use to this one; what a pass writes it writes whole, so nothing is kept, or it says so. The scene's
   depth is read as an attachment and by the shader at once */
void GLM_fn_vUseImage(VkCommandBuffer _hCommands, long _lImage, long _bWrite, long _bKeep, long _bCopy)
{
    GLM_tdstImage *p_stImage = &GLM_gs_a_stImage[_lImage];
    long bDepth = _lImage == GLM_C_lImageDepth || _lImage == GLM_C_lImageDepthOne || _lImage == GLM_C_lImageShadow;
    VkImageLayout eLayout;
    VkPipelineStageFlags2 ulStage;
    VkAccessFlags2 ulAccess;

    if ( !_bWrite )
    {
        eLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        ulStage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        ulAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        if ( _lImage == GLM_C_lImageDepth )
        {
            eLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
            ulStage |= VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            ulAccess |= VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
        }
        if ( p_stImage->eLayout == eLayout )
        {
            return;
        }
    }
    else if ( _bCopy )
    {
        eLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        ulStage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        ulAccess = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    }
    else if ( bDepth )
    {
        eLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        ulStage = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        ulAccess = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        if ( _lImage == GLM_C_lImageDepthOne )
        {
            ulStage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;      /* resolved into: a depth too counts as a colour there */
            ulAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
    }
    else
    {
        eLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ulStage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        ulAccess = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    }
    GLI_fn_vVKImageBarrier(_hCommands, p_stImage->hImage, bDepth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
                           _bWrite && !_bKeep ? VK_IMAGE_LAYOUT_UNDEFINED : p_stImage->eLayout, eLayout,
                           p_stImage->ulStage, p_stImage->ulAccess, ulStage, ulAccess);
    p_stImage->eLayout = eLayout;
    p_stImage->ulStage = ulStage;
    p_stImage->ulAccess = _bWrite ? ulAccess : 0;       /* after a read only the order counts */
}

/*----------------------------------------------------------------------------------------*/
/* An image drawn over a whole target                                                      */
/*----------------------------------------------------------------------------------------*/
static VkShaderModule GLM_fn_hCreatePassShader(const uint32_t *_p_ulCode, size_t _ulSize)
{
    VkShaderModuleCreateInfo stInfo;
    VkShaderModule hModule = VK_NULL_HANDLE;

    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stInfo.codeSize = _ulSize;
    stInfo.pCode = _p_ulCode;
    M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stInfo, NULL, &hModule);
    return hModule;
}

long GLM_fn_bMakePasses(void)
{
    VkSamplerCreateInfo stSampler;
    VkDescriptorSetLayoutBinding a2_stBinding[2];
    VkDescriptorSetLayoutCreateInfo stSetLayout;
    VkDescriptorPoolSize a2_stSize[2];
    VkDescriptorPoolCreateInfo stPool;
    VkDescriptorSetLayout a3_hSetLayout[3];
    VkPushConstantRange stRange;
    VkPipelineLayoutCreateInfo stLayout;

    if ( GLM_gs_hImageLayout != VK_NULL_HANDLE )
    {
        return 1;
    }
    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = stSampler.minFilter = VK_FILTER_LINEAR;
    stSampler.addressModeU = stSampler.addressModeV = stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if ( M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &GLM_gs_hImageSampler) != VK_SUCCESS )
    {
        return 0;
    }
    memset(a2_stBinding, 0, sizeof(a2_stBinding));
    a2_stBinding[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    a2_stBinding[1].binding = 1;
    a2_stBinding[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    a2_stBinding[1].pImmutableSamplers = &GLM_gs_hImageSampler;
    a2_stBinding[0].descriptorCount = a2_stBinding[1].descriptorCount = 1;
    a2_stBinding[0].stageFlags = a2_stBinding[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    memset(&stSetLayout, 0, sizeof(stSetLayout));
    stSetLayout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    stSetLayout.bindingCount = 2;
    stSetLayout.pBindings = a2_stBinding;
    a2_stSize[0].type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    a2_stSize[1].type = VK_DESCRIPTOR_TYPE_SAMPLER;
    a2_stSize[0].descriptorCount = a2_stSize[1].descriptorCount = GLM_C_lNbImages;
    memset(&stPool, 0, sizeof(stPool));
    stPool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    stPool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    stPool.maxSets = GLM_C_lNbImages;
    stPool.poolSizeCount = 2;
    stPool.pPoolSizes = a2_stSize;
    if ( M_VK(CreateDescriptorSetLayout)(GLI_g_hVKDevice, &stSetLayout, NULL, &GLM_gs_hImageSetLayout) != VK_SUCCESS
         || M_VK(CreateDescriptorPool)(GLI_g_hVKDevice, &stPool, NULL, &GLM_gs_hImagePool) != VK_SUCCESS )
    {
        return 0;
    }
    a3_hSetLayout[0] = a3_hSetLayout[1] = a3_hSetLayout[2] = GLM_gs_hImageSetLayout;
    stRange.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    stRange.offset = 0;
    stRange.size = 4 * sizeof(float);
    memset(&stLayout, 0, sizeof(stLayout));
    stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    stLayout.setLayoutCount = 3;
    stLayout.pSetLayouts = a3_hSetLayout;
    stLayout.pushConstantRangeCount = 1;
    stLayout.pPushConstantRanges = &stRange;
    return M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &GLM_gs_hImageLayout) == VK_SUCCESS;
}

long GLM_fn_bMakeImagePipeline(long _lTarget, VkFormat _eFormat, VkFormat _eDepthFormat, VkSampleCountFlagBits _eSamples)
{
    static const VkDynamicState a2_eDynamic[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    static const VkSpecializationMapEntry stEntry = { 0, 0, sizeof(int32_t) };
    VkSpecializationInfo stSpecial;
    VkPipelineShaderStageCreateInfo a2_stStage[2];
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
    long bMade;

    if ( GLM_gs_a_hImagePipeline[_lTarget] != VK_NULL_HANDLE && GLM_gs_a_eTargetFormat[_lTarget] == _eFormat
         && GLM_gs_a_eTargetSamples[_lTarget] == _eSamples )
    {
        return 1;
    }
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_a_hImagePipeline[_lTarget], NULL);
    GLM_gs_a_hImagePipeline[_lTarget] = VK_NULL_HANDLE;
    GLM_gs_a_eTargetFormat[_lTarget] = _eFormat;
    GLM_gs_a_eTargetSamples[_lTarget] = _eSamples;
    memset(a2_stStage, 0, sizeof(a2_stStage));
    a2_stStage[0].sType = a2_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a2_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a2_stStage[0].module = GLM_fn_hCreatePassShader(GLM_gs_a_ulImageVertex, sizeof(GLM_gs_a_ulImageVertex));
    a2_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a2_stStage[1].module = GLM_fn_hCreatePassShader(GLM_gs_a_stOver[_lTarget].p_ulFragment, GLM_gs_a_stOver[_lTarget].ulSize);
    stSpecial.mapEntryCount = 1;
    stSpecial.pMapEntries = &stEntry;
    stSpecial.dataSize = sizeof(int32_t);
    stSpecial.pData = &GLM_gs_a_stOver[_lTarget].lStep;
    a2_stStage[1].pSpecializationInfo = &stSpecial;
    a2_stStage[0].pName = a2_stStage[1].pName = "main";
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewport.viewportCount = stViewport.scissorCount = 1;
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.cullMode = VK_CULL_MODE_NONE;
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = _eSamples;
    memset(&stDepth, 0, sizeof(stDepth));           /* no test, no write */
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    memset(&stBlendAttachment, 0, sizeof(stBlendAttachment));
    stBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    stBlendAttachment.blendEnable = GLM_gs_a_stOver[_lTarget].bAdd != 0;
    stBlendAttachment.srcColorBlendFactor = stBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
    stBlendAttachment.srcAlphaBlendFactor = stBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    memset(&stBlend, 0, sizeof(stBlend));
    stBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    stBlend.attachmentCount = 1;
    stBlend.pAttachments = &stBlendAttachment;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = 2;
    stDynamic.pDynamicStates = a2_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.colorAttachmentCount = 1;
    stRendering.pColorAttachmentFormats = &_eFormat;
    stRendering.depthAttachmentFormat = _eDepthFormat;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    stInfo.pNext = &stRendering;
    stInfo.stageCount = 2;
    stInfo.pStages = a2_stStage;
    stInfo.pVertexInputState = &stVertexInput;
    stInfo.pInputAssemblyState = &stAssembly;
    stInfo.pViewportState = &stViewport;
    stInfo.pRasterizationState = &stRaster;
    stInfo.pMultisampleState = &stMultisample;
    stInfo.pDepthStencilState = &stDepth;
    stInfo.pColorBlendState = &stBlend;
    stInfo.pDynamicState = &stDynamic;
    stInfo.layout = GLM_gs_hImageLayout;
    bMade = a2_stStage[0].module != VK_NULL_HANDLE && a2_stStage[1].module != VK_NULL_HANDLE
            && M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_a_hImagePipeline[_lTarget]) == VK_SUCCESS;
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[0].module, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[1].module, NULL);
    return bMade;
}

/* inside the scissor set, over a target of _stExtent; _lSecond, _lThird: more images to read, -1: none; the last two are the shader's */
void GLM_fn_vDrawOverThird(VkCommandBuffer _hCommands, long _lTarget, long _lImage, long _lSecond, long _lThird, VkExtent2D _stExtent, float _xFirst, float _xSecond)
{
    VkDescriptorSet a3_hSet[3];
    float a4_xOver[4];
    VkViewport stViewport;

    a3_hSet[0] = GLM_gs_a_stImage[_lImage].hSet;
    a3_hSet[1] = _lSecond >= 0 ? GLM_gs_a_stImage[_lSecond].hSet : a3_hSet[0];
    a3_hSet[2] = _lThird >= 0 ? GLM_gs_a_stImage[_lThird].hSet : a3_hSet[0];
    a4_xOver[0] = 1.0f / (float)_stExtent.width;
    a4_xOver[1] = 1.0f / (float)_stExtent.height;
    a4_xOver[2] = _xFirst;
    a4_xOver[3] = _xSecond;

    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.width = (float)_stExtent.width;
    stViewport.height = (float)_stExtent.height;
    stViewport.maxDepth = 1.0f;
    M_VK(CmdSetViewport)(_hCommands, 0, 1, &stViewport);
    M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_a_hImagePipeline[_lTarget]);
    M_VK(CmdBindDescriptorSets)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_hImageLayout, 0, 3, a3_hSet, 0, NULL);
    M_VK(CmdPushConstants)(_hCommands, GLM_gs_hImageLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(a4_xOver), a4_xOver);
    M_VK(CmdDraw)(_hCommands, 3, 1, 0, 0);
}

void GLM_fn_vDrawOver(VkCommandBuffer _hCommands, long _lTarget, long _lImage, long _lSecond, VkExtent2D _stExtent, float _xFirst, float _xSecond)
{
    GLM_fn_vDrawOverThird(_hCommands, _lTarget, _lImage, _lSecond, -1, _stExtent, _xFirst, _xSecond);
}

/* pixel by pixel, inside the scissor set */
void GLM_fn_vDrawImage(VkCommandBuffer _hCommands, long _lTarget, long _lImage)
{
    GLM_fn_vDrawOver(_hCommands, _lTarget, _lImage, -1, GLM_gs_a_stImage[_lImage].stExtent, 0.0f, 0.0f);
}

/*----------------------------------------------------------------------------------------*/
/* The passes                                                                              */
/*----------------------------------------------------------------------------------------*/
static long GLM_fn_bTimes(void)
{
    if ( GLM_gs_bTimes < 0 )
    {
        const char *szFile = SDL_getenv("R2_VK_PASSTIMES");

        GLM_gs_p_stTimes = szFile != NULL ? fopen(szFile, "w") : NULL;
        GLM_gs_bTimes = GLM_gs_p_stTimes != NULL;
    }
    return GLM_gs_bTimes;
}

/* the times of the frame these commands drew last, done; then the queries for this one */
static void GLM_fn_vStartTimes(const GLI_tdstVKHandOver *_p_stFrame, const GLM_tdstPass *_d_stPass, long _lNbPasses)
{
    VkQueryPool *p_hTimes = &GLM_gs_a_hTimes[_p_stFrame->lFrame];
    long lPass;

    if ( *p_hTimes == VK_NULL_HANDLE )
    {
        VkQueryPoolCreateInfo stInfo;

        memset(&stInfo, 0, sizeof(stInfo));
        stInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        stInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        stInfo.queryCount = 2 * GLM_C_lMaxPasses;
        if ( M_VK(CreateQueryPool)(GLI_g_hVKDevice, &stInfo, NULL, p_hTimes) != VK_SUCCESS )
        {
            *p_hTimes = VK_NULL_HANDLE;
            GLM_gs_bTimes = 0;
            return;
        }
    }
    for ( lPass = 0 ; lPass < _lNbPasses ; lPass++ )
    {
        uint64_t a2_ulTime[2];

        if ( (GLM_gs_a_ulTimed[_p_stFrame->lFrame] & (1u << lPass))
             && M_VK(GetQueryPoolResults)(GLI_g_hVKDevice, *p_hTimes, (uint32_t)(2 * lPass), 2, sizeof(a2_ulTime), a2_ulTime,
                                          sizeof(uint64_t), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS )
        {
            GLM_gs_a_dTime[lPass] += (double)(a2_ulTime[1] - a2_ulTime[0]) * GLI_g_stVKDeviceProperties.limits.timestampPeriod * 1e-6;
        }
    }
    GLM_gs_a_ulTimed[_p_stFrame->lFrame] = 0;
    if ( ++GLM_gs_lNbTimed == C_lNbTimedFrames )
    {
        for ( lPass = 0 ; lPass < _lNbPasses ; lPass++ )
        {
            fprintf(GLM_gs_p_stTimes, "%s %.3f ", _d_stPass[lPass].szName, GLM_gs_a_dTime[lPass] / C_lNbTimedFrames);
            GLM_gs_a_dTime[lPass] = 0.0;
        }
        fprintf(GLM_gs_p_stTimes, "ms\n");
        fflush(GLM_gs_p_stTimes);
        GLM_gs_lNbTimed = 0;
    }
    M_VK(CmdResetQueryPool)(_p_stFrame->hCommands, *p_hTimes, 0, 2 * GLM_C_lMaxPasses);
}

void GLM_fn_vRunPasses(const GLI_tdstVKHandOver *_p_stFrame, const GLM_tdstPass *_d_stPass, long _lNbPasses)
{
    long lPass, lImage;

    if ( GLM_fn_bTimes() )
    {
        GLM_fn_vStartTimes(_p_stFrame, _d_stPass, _lNbPasses);
    }
    for ( lPass = 0 ; lPass < _lNbPasses ; lPass++ )
    {
        const GLM_tdstPass *p_stPass = &_d_stPass[lPass];

        if ( p_stPass->p_fn_bWanted != NULL && !p_stPass->p_fn_bWanted(_p_stFrame) )
        {
            continue;
        }
        if ( GLM_gs_bTimes )
        {
            M_VK(CmdWriteTimestamp2)(_p_stFrame->hCommands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                     GLM_gs_a_hTimes[_p_stFrame->lFrame], (uint32_t)(2 * lPass));
        }
        for ( lImage = 0 ; lImage < GLM_C_lNbImages ; lImage++ )
        {
            /* one that is not made has no part in this frame (the resolved picture without anti-aliasing, ..) */
            if ( ((p_stPass->ulReads | p_stPass->ulWrites) & (1u << lImage)) && GLM_gs_a_stImage[lImage].hImage != VK_NULL_HANDLE )
            {
                GLM_fn_vUseImage(_p_stFrame->hCommands, lImage, (p_stPass->ulWrites & (1u << lImage)) != 0,
                                 (p_stPass->ulKeeps & (1u << lImage)) != 0, p_stPass->bCopy);
            }
        }
        p_stPass->p_fn_vRecord(_p_stFrame);
        if ( GLM_gs_bTimes )
        {
            M_VK(CmdWriteTimestamp2)(_p_stFrame->hCommands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                     GLM_gs_a_hTimes[_p_stFrame->lFrame], (uint32_t)(2 * lPass + 1));
            GLM_gs_a_ulTimed[_p_stFrame->lFrame] |= 1u << lPass;
        }
    }
}

void GLM_fn_vDropImageOf(long _lImage)
{
    GLM_fn_vDropImage(&GLM_gs_a_stImage[_lImage]);
}

void GLM_fn_vClosePasses(void)
{
    long i;

    for ( i = 0 ; i < GLM_C_lNbImages ; i++ )
    {
        GLM_fn_vDropImage(&GLM_gs_a_stImage[i]);
    }
    for ( i = 0 ; i < GLM_C_lNbTargets ; i++ )
    {
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_a_hImagePipeline[i], NULL);
        GLM_gs_a_hImagePipeline[i] = VK_NULL_HANDLE;
    }
    for ( i = 0 ; i < C_lVKNbFrames ; i++ )
    {
        M_VK(DestroyQueryPool)(GLI_g_hVKDevice, GLM_gs_a_hTimes[i], NULL);
        GLM_gs_a_hTimes[i] = VK_NULL_HANDLE;
        GLM_gs_a_ulTimed[i] = 0;
    }
    M_VK(DestroyDescriptorPool)(GLI_g_hVKDevice, GLM_gs_hImagePool, NULL);
    M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, GLM_gs_hImageLayout, NULL);
    M_VK(DestroyDescriptorSetLayout)(GLI_g_hVKDevice, GLM_gs_hImageSetLayout, NULL);
    M_VK(DestroySampler)(GLI_g_hVKDevice, GLM_gs_hImageSampler, NULL);
    GLM_gs_hImageSampler = VK_NULL_HANDLE;
    GLM_gs_hImagePool = VK_NULL_HANDLE;
    GLM_gs_hImageLayout = VK_NULL_HANDLE;
    GLM_gs_hImageSetLayout = VK_NULL_HANDLE;
}
