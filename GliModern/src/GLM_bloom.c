/*
 ----------------------------------------------------------------------------------------
  GLM_bloom.c : what is brighter than white in the finished scene spreads around it. The bright
  parts go into an image of a quarter of the size, are halved step by step, and come back
  up, each step added to the next larger one: a narrow and a wide blur at once, with small
  images only. GLM_Tone.frag adds the result. Its steps are one pass of the list (GLM_scene.c).
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "GLI/GLD.h"

#include <SDL3/SDL.h>
#include <string.h>

#define C_eBloomFormat  VK_FORMAT_B10G11R11_UFLOAT_PACK32
#define C_xWider        0.8f        /* what a wider step gives against the one before */

static long         GLM_gs_bBloomAsked = -1, GLM_gs_bToneAsked = -1;   /* -1: not read yet */
static VkExtent2D   GLM_gs_a_stBloomExtent[GLM_C_lNbBlooms];
static long         GLM_gs_lNbBlooms = 0;

/* Port Options' setting; R2_BLOOM=0 in the environment: none */
static long GLM_fn_bBloomAsked(void)
{
    if ( GLM_gs_bBloomAsked < 0 )
    {
        const char *szValue = SDL_getenv("R2_BLOOM");

        GLM_gs_bBloomAsked = szValue == NULL || szValue[0] != '0';
    }
    return GLM_gs_bBloomAsked && GLD_PC_lGetQuality(GLD_PC_C_lQualityBloom) != 0;
}

long GLM_fn_bBlooms(void)
{
    return GLM_fn_bBloomAsked() && GLM_gs_lNbBlooms > 1;
}

/* R2_TONEMAP=0: what is above white is cut */
long GLM_fn_bTones(void)
{
    if ( GLM_gs_bToneAsked < 0 )
    {
        const char *szValue = SDL_getenv("R2_TONEMAP");

        GLM_gs_bToneAsked = szValue == NULL || szValue[0] != '0';
    }
    return GLM_gs_bToneAsked;
}

long GLM_fn_bMakeBloom(VkExtent2D _stExtent)
{
    VkExtent2D stExtent;
    long i;

    if ( !GLM_fn_bBloomAsked() )
    {
        return 1;
    }
    stExtent.width = (_stExtent.width + 3) / 4;
    stExtent.height = (_stExtent.height + 3) / 4;
    /* down to about 8 lines: the widest blur is the same part of the picture at every size */
    for ( i = 0 ; i < GLM_C_lNbBlooms && (i == 0 || stExtent.height >= 6) ; i++ )
    {
        if ( !GLM_fn_bMakeImage(GLM_C_lImageBloom + i, C_eBloomFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                stExtent, VK_SAMPLE_COUNT_1_BIT) )
        {
            return 0;
        }
        GLM_gs_a_stBloomExtent[i] = stExtent;
        stExtent.width = (stExtent.width + 1) / 2;
        stExtent.height = (stExtent.height + 1) / 2;
    }
    GLM_gs_lNbBlooms = i;
    for ( ; i < GLM_C_lNbBlooms ; i++ )
    {
        GLM_fn_vDropImageOf(GLM_C_lImageBloom + i);
    }
    return GLM_fn_bMakeImagePipeline(GLM_C_lTargetBright, C_eBloomFormat, VK_FORMAT_UNDEFINED, VK_SAMPLE_COUNT_1_BIT)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetHalf, C_eBloomFormat, VK_FORMAT_UNDEFINED, VK_SAMPLE_COUNT_1_BIT)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetWider, C_eBloomFormat, VK_FORMAT_UNDEFINED, VK_SAMPLE_COUNT_1_BIT)
           && GLM_fn_bMakeImagePipeline(GLM_C_lTargetWidest, C_eBloomFormat, VK_FORMAT_UNDEFINED, VK_SAMPLE_COUNT_1_BIT);
}

/* image _lFrom over the whole of the bloom's image _lInto */
static void GLM_fn_vStep(VkCommandBuffer _hCommands, long _lTarget, long _lFrom, long _lInto, float _xShare)
{
    VkRenderingAttachmentInfo stColor;
    VkRenderingInfo stInfo;
    long bKeep = _lTarget == GLM_C_lTargetWider;

    GLM_fn_vUseImage(_hCommands, _lFrom, 0, 0, 0);
    GLM_fn_vUseImage(_hCommands, GLM_C_lImageBloom + _lInto, 1, bKeep, 0);
    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = GLM_fn_hGetView(GLM_C_lImageBloom + _lInto);
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = bKeep ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = GLM_gs_a_stBloomExtent[_lInto];
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    M_VK(CmdBeginRendering)(_hCommands, &stInfo);
    M_VK(CmdSetScissor)(_hCommands, 0, 1, &stInfo.renderArea);
    GLM_fn_vDrawOver(_hCommands, _lTarget, _lFrom, -1, GLM_gs_a_stBloomExtent[_lInto], _xShare, 0.0f);
    M_VK(CmdEndRendering)(_hCommands);
}

void GLM_fn_vRecordBloom(VkCommandBuffer _hCommands)
{
    float xSum = 0.0f, xShare = 1.0f;
    long i;

    GLM_fn_vStep(_hCommands, GLM_C_lTargetBright, GLM_C_lImageScene, 0, 1.0f);
    for ( i = 1 ; i < GLM_gs_lNbBlooms ; i++ )
    {
        GLM_fn_vStep(_hCommands, GLM_C_lTargetHalf, GLM_C_lImageBloom + i - 1, i, 1.0f);
        xSum += xShare;
        xShare *= C_xWider;
    }
    for ( i = GLM_gs_lNbBlooms - 1 ; i > 1 ; i-- )
    {
        GLM_fn_vStep(_hCommands, GLM_C_lTargetWider, GLM_C_lImageBloom + i, i - 1, C_xWider);
    }
    /* the largest gets the others alone: its own pixels would be seen */
    GLM_fn_vStep(_hCommands, GLM_C_lTargetWidest, GLM_C_lImageBloom + 1, 0, 1.0f / xSum);
}

void GLM_fn_vCloseBloom(void)
{
    GLM_gs_lNbBlooms = 0;
}
