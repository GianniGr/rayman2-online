/*
 ----------------------------------------------------------------------------------------
  GLM_frame.c : the modern renderer's frame (docs/PLAN.md "The frame"): the marks around
  the world, and the picture into the driver's target.

  What it makes on the device is made on first use and dropped when the driver closes the
  device (GLI_g_p_fn_vVKModernClose).
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"
#include "GliModern/GliModern.h"
#include "GLI/GLD.h"

#include <SDL3/SDL.h>
#include <string.h>

/* SPIR-V of shaders/ (generated at build time, CMakeLists.txt) */
#include "GliModern/GLM_Shaders.h"

static long                  GLM_gs_bAsked = -1;            /* -1: not read yet */
static long                  GLM_gs_bInWorld = 0;
static VkPipelineLayout      GLM_gs_hPictureLayout = VK_NULL_HANDLE;
static VkPipeline            GLM_gs_hPicturePipeline = VK_NULL_HANDLE;
static VkFormat              GLM_gs_ePictureFormat;         /* what the pipeline was made for */
static VkSampleCountFlagBits GLM_gs_ePictureSamples;

long GLM_fn_bIsOn(void)
{
    if ( GLM_gs_bAsked < 0 )
    {
        const char *szValue = SDL_getenv("R2_MODERN");

        GLM_gs_bAsked = szValue != NULL && szValue[0] == '1';
    }
    return GLM_gs_bAsked && GLI_g_hVKDevice != VK_NULL_HANDLE && GLI_g_bVKModern;
}

/* the device closes, idle: everything made on it goes */
static void GLM_fn_vClose(void)
{
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_hPicturePipeline, NULL);
    M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, GLM_gs_hPictureLayout, NULL);
    GLM_gs_hPicturePipeline = VK_NULL_HANDLE;
    GLM_gs_hPictureLayout = VK_NULL_HANDLE;
    GLM_gs_bInWorld = 0;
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

/* the picture's pipeline for the driver's target; made again when its format or its samples
   change (the driver waited for the device then) */
static long GLM_fn_bMakePicturePipeline(const GLI_tdstVKHandOver *p_stFrame)
{
    static const VkDynamicState a_eDynamic[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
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
    VkPipelineLayoutCreateInfo stLayout;
    VkGraphicsPipelineCreateInfo stInfo;

    if ( GLM_gs_hPicturePipeline != VK_NULL_HANDLE && GLM_gs_ePictureFormat == p_stFrame->eColorFormat
         && GLM_gs_ePictureSamples == p_stFrame->eSamples )
    {
        return 1;
    }
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_hPicturePipeline, NULL);
    GLM_gs_hPicturePipeline = VK_NULL_HANDLE;
    if ( GLM_gs_hPictureLayout == VK_NULL_HANDLE )
    {
        memset(&stLayout, 0, sizeof(stLayout));
        stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        if ( M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &GLM_gs_hPictureLayout) != VK_SUCCESS )
        {
            return 0;
        }
    }
    memset(a_stStage, 0, sizeof(a_stStage));
    a_stStage[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a_stStage[0].module = GLM_fn_hCreateShader(GLM_gs_a_ulPictureVertex, sizeof(GLM_gs_a_ulPictureVertex));
    a_stStage[0].pName = "main";
    a_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a_stStage[1].module = GLM_fn_hCreateShader(GLM_gs_a_ulPictureFragment, sizeof(GLM_gs_a_ulPictureFragment));
    a_stStage[1].pName = "main";
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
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
    stRaster.cullMode = VK_CULL_MODE_NONE;
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = p_stFrame->eSamples;
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    memset(&stBlendAttachment, 0, sizeof(stBlendAttachment));   /* the target's alpha keeps its clear value 1 */
    stBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
    memset(&stBlend, 0, sizeof(stBlend));
    stBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    stBlend.attachmentCount = 1;
    stBlend.pAttachments = &stBlendAttachment;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = 2;
    stDynamic.pDynamicStates = a_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.colorAttachmentCount = 1;
    stRendering.pColorAttachmentFormats = &p_stFrame->eColorFormat;
    stRendering.depthAttachmentFormat = p_stFrame->eDepthFormat;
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
    stInfo.layout = GLM_gs_hPictureLayout;
    if ( a_stStage[0].module == VK_NULL_HANDLE || a_stStage[1].module == VK_NULL_HANDLE
         || M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_hPicturePipeline) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliModern: the picture's pipeline failed");
        GLM_gs_hPicturePipeline = VK_NULL_HANDLE;
    }
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a_stStage[0].module, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a_stStage[1].module, NULL);
    GLM_gs_ePictureFormat = p_stFrame->eColorFormat;
    GLM_gs_ePictureSamples = p_stFrame->eSamples;
    return GLM_gs_hPicturePipeline != VK_NULL_HANDLE;
}

/* in the driver's rendering: the finished picture over the world's clip window */
static void GLM_fn_vDrawPicture(const GLI_tdstVKHandOver *p_stFrame)
{
    VkViewport stViewport;

    if ( !GLM_fn_bMakePicturePipeline(p_stFrame) )
    {
        return;
    }
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.width = (float)p_stFrame->stExtent.width;
    stViewport.height = (float)p_stFrame->stExtent.height;
    stViewport.maxDepth = 1.0f;
    M_VK(CmdSetViewport)(p_stFrame->hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(p_stFrame->hCommands, 0, 1, &p_stFrame->stClipWindow);
    M_VK(CmdBindPipeline)(p_stFrame->hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_hPicturePipeline);
    M_VK(CmdDraw)(p_stFrame->hCommands, 3, 1, 0, 0);
}

void GLM_fn_vBeginWorld(void)
{
    if ( !GLM_fn_bIsOn() )
    {
        return;
    }
    GLI_g_p_fn_vVKModernClose = GLM_fn_vClose;
    GLM_gs_bInWorld = 1;
    GLI_VK_fn_vWithholdDraws(1);
}

void GLM_fn_vEndWorld(const struct GLD_tdstViewportAttributes_ *_p_stVpt, long bShown)
{
    float a4_xClipWindow[4];

    if ( !GLM_gs_bInWorld )
    {
        return;
    }
    GLM_gs_bInWorld = 0;
    GLI_VK_fn_vWithholdDraws(0);
    if ( bShown )
    {
        a4_xClipWindow[0] = (float)_p_stVpt->dwClipLeftInPix;
        a4_xClipWindow[1] = (float)_p_stVpt->dwClipRightInPix;
        a4_xClipWindow[2] = (float)_p_stVpt->dwClipTopInPix;
        a4_xClipWindow[3] = (float)_p_stVpt->dwClipBottomInPix;
        GLI_VK_fn_vHandOver(a4_xClipWindow, GLM_fn_vDrawPicture);
    }
}
