/*
 ----------------------------------------------------------------------------------------
  vk_tex.c : textures of the Vulkan driver: the engine's textures into images, their texels
  packed and widened as tex_convert.c does it (format choice, colour key), as the OpenGL
  driver's ogl_tex.c; and the uploads that fill images through a staging buffer.
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"
#include "PRF.h"
#include "GliDX6vf/GLI_TexConvert.h"
#include "GLI/Specif/textu_st.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#define C_ulStagingSize     0x1000000u      /* 16 MB, made larger for a larger level */

/* the uploads: one command buffer recording copies from one staging buffer */
static VkCommandPool    gs_hUploadPool = VK_NULL_HANDLE;
static VkCommandBuffer  gs_hUploadCommands = VK_NULL_HANDLE;
static VkFence          gs_hUploadFence = VK_NULL_HANDLE;
static VkBuffer         gs_hStaging = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hStagingMemory = VK_NULL_HANDLE;
static unsigned char   *gs_p_ucStaging = NULL;
static VkDeviceSize     gs_ulStagingSize = 0;
static VkDeviceSize     gs_ulStagingUsed = 0;
static long             gs_bRecording = 0;
static long             gs_bUploadSent = 0;    /* sent and not waited for: the commands and the staging buffer in use */
static long             gs_bBufferCopies = 0;  /* buffer copies recorded: a barrier before the flush */

static void fn_vImageBarrier(VkImage hImage, VkImageLayout eOld, VkImageLayout eNew,
                             VkPipelineStageFlags2 ulSrcStage, VkAccessFlags2 ulSrcAccess,
                             VkPipelineStageFlags2 ulDstStage, VkAccessFlags2 ulDstAccess)
{
    VkImageMemoryBarrier2 stBarrier;
    VkDependencyInfo stInfo;

    memset(&stBarrier, 0, sizeof(stBarrier));
    stBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    stBarrier.srcStageMask = ulSrcStage;
    stBarrier.srcAccessMask = ulSrcAccess;
    stBarrier.dstStageMask = ulDstStage;
    stBarrier.dstAccessMask = ulDstAccess;
    stBarrier.oldLayout = eOld;
    stBarrier.newLayout = eNew;
    stBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    stBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    stBarrier.image = hImage;
    stBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stBarrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    stBarrier.subresourceRange.layerCount = 1;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    stInfo.imageMemoryBarrierCount = 1;
    stInfo.pImageMemoryBarriers = &stBarrier;
    M_VK(CmdPipelineBarrier2)(gs_hUploadCommands, &stInfo);
}

/* the uploads sent last done: what they used is free again. The frames wait for nothing here: they are sent after their
   uploads and the queue keeps the order */
static void fn_vWaitForUploads(void)
{
    if ( gs_bUploadSent )
    {
        M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &gs_hUploadFence, VK_TRUE, UINT64_MAX);
        M_VK(ResetFences)(GLI_g_hVKDevice, 1, &gs_hUploadFence);
        gs_bUploadSent = 0;
    }
}

/* the command buffer begun, if it is not (its pool, fence and the staging buffer made once) */
static long fn_bBeginUploads(void)
{
    VkCommandBufferBeginInfo stBegin;

    if ( gs_bRecording )
    {
        return 1;
    }
    if ( gs_hUploadPool == VK_NULL_HANDLE )
    {
        VkCommandPoolCreateInfo stPool;
        VkCommandBufferAllocateInfo stCommands;
        VkFenceCreateInfo stFence;

        memset(&stPool, 0, sizeof(stPool));
        stPool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        stPool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        stPool.queueFamilyIndex = (uint32_t)GLI_g_ulVKQueueFamily;
        if ( M_VK(CreateCommandPool)(GLI_g_hVKDevice, &stPool, NULL, &gs_hUploadPool) != VK_SUCCESS )
        {
            gs_hUploadPool = VK_NULL_HANDLE;
            return 0;
        }
        memset(&stCommands, 0, sizeof(stCommands));
        stCommands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        stCommands.commandPool = gs_hUploadPool;
        stCommands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        stCommands.commandBufferCount = 1;
        M_VK(AllocateCommandBuffers)(GLI_g_hVKDevice, &stCommands, &gs_hUploadCommands);
        memset(&stFence, 0, sizeof(stFence));
        stFence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        M_VK(CreateFence)(GLI_g_hVKDevice, &stFence, NULL, &gs_hUploadFence);
    }
    if ( gs_hStaging == VK_NULL_HANDLE )
    {
        void *p_vData;

        if ( !GLI_fn_bCreateVKBuffer(gs_ulStagingSize > C_ulStagingSize ? gs_ulStagingSize : C_ulStagingSize,
                                     VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &gs_hStaging, &gs_hStagingMemory, &p_vData) )
        {
            return 0;
        }
        gs_p_ucStaging = (unsigned char *)p_vData;
        if ( gs_ulStagingSize < C_ulStagingSize )
        {
            gs_ulStagingSize = C_ulStagingSize;
        }
    }
    fn_vWaitForUploads();
    M_VK(ResetCommandBuffer)(gs_hUploadCommands, 0);
    memset(&stBegin, 0, sizeof(stBegin));
    stBegin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    stBegin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    M_VK(BeginCommandBuffer)(gs_hUploadCommands, &stBegin);
    gs_ulStagingUsed = 0;
    gs_bRecording = 1;
    return 1;
}

/* the copies recorded so far, sent: done before anything sent after them reads what they fill */
void __cdecl GLI_fn_vFlushTextureUploads(void)
{
    VkCommandBufferSubmitInfo stCommands;
    VkSubmitInfo2 stInfo;

    if ( !gs_bRecording )
    {
        return;
    }
    if ( gs_bBufferCopies )
    {
        /* the copied buffers read as vertices, indices and storage by later submissions */
        VkMemoryBarrier2 stBarrier;
        VkDependencyInfo stDependency;

        memset(&stBarrier, 0, sizeof(stBarrier));
        stBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
        stBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
        stBarrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        stBarrier.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        stBarrier.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT
                                  | VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
        memset(&stDependency, 0, sizeof(stDependency));
        stDependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        stDependency.memoryBarrierCount = 1;
        stDependency.pMemoryBarriers = &stBarrier;
        M_VK(CmdPipelineBarrier2)(gs_hUploadCommands, &stDependency);
        gs_bBufferCopies = 0;
    }
    M_VK(EndCommandBuffer)(gs_hUploadCommands);
    memset(&stCommands, 0, sizeof(stCommands));
    stCommands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    stCommands.commandBuffer = gs_hUploadCommands;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    stInfo.commandBufferInfoCount = 1;
    stInfo.pCommandBufferInfos = &stCommands;
    gs_bUploadSent = M_VK(QueueSubmit2)(GLI_g_hVKQueue, 1, &stInfo, gs_hUploadFence) == VK_SUCCESS;
    gs_bRecording = 0;
    gs_ulStagingUsed = 0;
}

long __cdecl GLI_fn_bBeginTextureUpload(GLI_tdstVKTexture *p_stTexture, long lNbLevels)
{
    (void)lNbLevels;
    if ( !fn_bBeginUploads() )
    {
        return 0;
    }
    fn_vImageBarrier(p_stTexture->hImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    return 1;
}

void * __cdecl GLI_fn_p_vTextureUploadLevel(GLI_tdstVKTexture *p_stTexture, long lLevel, long lWidth, long lHeight)
{
    VkDeviceSize ulBytes = (VkDeviceSize)lWidth * (VkDeviceSize)lHeight * 4;
    VkBufferImageCopy stCopy;
    unsigned char *p_ucTexels;

    if ( !gs_bRecording )
    {
        return NULL;
    }
    if ( gs_ulStagingUsed + ulBytes > gs_ulStagingSize )
    {
        /* full: the copies so far sent, the image staying in its copy layout */
        GLI_fn_vFlushTextureUploads();
        if ( ulBytes > gs_ulStagingSize )
        {
            fn_vWaitForUploads();
            M_VK(DestroyBuffer)(GLI_g_hVKDevice, gs_hStaging, NULL);
            M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hStagingMemory, NULL);
            gs_hStaging = VK_NULL_HANDLE;
            gs_ulStagingSize = ulBytes;
        }
        if ( !fn_bBeginUploads() )
        {
            return NULL;
        }
    }
    p_ucTexels = gs_p_ucStaging + gs_ulStagingUsed;
    memset(&stCopy, 0, sizeof(stCopy));
    stCopy.bufferOffset = gs_ulStagingUsed;
    stCopy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.imageSubresource.mipLevel = (uint32_t)lLevel;
    stCopy.imageSubresource.layerCount = 1;
    stCopy.imageExtent.width = (uint32_t)lWidth;
    stCopy.imageExtent.height = (uint32_t)lHeight;
    stCopy.imageExtent.depth = 1;
    M_VK(CmdCopyBufferToImage)(gs_hUploadCommands, gs_hStaging, p_stTexture->hImage,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stCopy);
    gs_ulStagingUsed += (ulBytes + 15) & ~(VkDeviceSize)15;
    return p_ucTexels;
}

void __cdecl GLI_fn_vEndTextureUpload(GLI_tdstVKTexture *p_stTexture, long lNbLevels)
{
    (void)lNbLevels;
    if ( !gs_bRecording )
    {
        return;
    }
    fn_vImageBarrier(p_stTexture->hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

void * __cdecl GLI_fn_p_vBufferUpload(VkBuffer hBuffer, VkDeviceSize ulOffset, VkDeviceSize ulBytes)
{
    VkBufferCopy stCopy;
    unsigned char *p_ucBytes;

    if ( !fn_bBeginUploads() )
    {
        return NULL;
    }
    if ( gs_ulStagingUsed + ulBytes > gs_ulStagingSize )
    {
        /* full: the copies so far sent */
        GLI_fn_vFlushTextureUploads();
        if ( ulBytes > gs_ulStagingSize )
        {
            fn_vWaitForUploads();
            M_VK(DestroyBuffer)(GLI_g_hVKDevice, gs_hStaging, NULL);
            M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hStagingMemory, NULL);
            gs_hStaging = VK_NULL_HANDLE;
            gs_ulStagingSize = ulBytes;
        }
        if ( !fn_bBeginUploads() )
        {
            return NULL;
        }
    }
    p_ucBytes = gs_p_ucStaging + gs_ulStagingUsed;
    stCopy.srcOffset = gs_ulStagingUsed;
    stCopy.dstOffset = ulOffset;
    stCopy.size = ulBytes;
    M_VK(CmdCopyBuffer)(gs_hUploadCommands, gs_hStaging, hBuffer, 1, &stCopy);
    gs_ulStagingUsed += (ulBytes + 15) & ~(VkDeviceSize)15;
    gs_bBufferCopies = 1;
    return p_ucBytes;
}

void __cdecl GLI_fn_vCloseTextureUploads(void)
{
    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return;
    }
    GLI_fn_vFlushTextureUploads();
    fn_vWaitForUploads();
    if ( gs_hStaging != VK_NULL_HANDLE )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, gs_hStaging, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hStagingMemory, NULL);
    }
    if ( gs_hUploadPool != VK_NULL_HANDLE )
    {
        M_VK(DestroyFence)(GLI_g_hVKDevice, gs_hUploadFence, NULL);
        M_VK(DestroyCommandPool)(GLI_g_hVKDevice, gs_hUploadPool, NULL);
    }
    gs_hStaging = VK_NULL_HANDLE;
    gs_hStagingMemory = VK_NULL_HANDLE;
    gs_p_ucStaging = NULL;
    gs_ulStagingSize = 0;
    gs_hUploadPool = VK_NULL_HANDLE;
    gs_hUploadCommands = VK_NULL_HANDLE;
    gs_hUploadFence = VK_NULL_HANDLE;
}

/* what the texture shows, by how its file's name begins: the engine has no mark for it. Each name was looked at in the
   levels; the list is docs/PLAN.md's "Kinds of surface" */
static long GLI_fn_lSurfaceOfTexture(const struct GLI_tdstTexture_ *_p_stTexture)
{
    static const struct
    {
        const char *szName;
        long        lSurface;
    } s_a_stName[] =
    {
        /* the other textures that are added show daylight or what is lit already */
        { "faisc", C_lVKSurfaceGlows }, { "laser_map", C_lVKSurfaceGlows }, { "flamp_", C_lVKSurfaceGlows }, { "boule_de_feu", C_lVKSurfaceGlows },
        { "flash1_", C_lVKSurfaceGlows }, { "plouf_lave", C_lVKSurfaceGlows },
        { "pirates_fer01", C_lVKSurfaceMetal }, { "pirates_plaq", C_lVKSurfaceMetal }, { "cime_tuy0", C_lVKSurfaceMetal },
        { "machine_base_tuyo", C_lVKSurfaceMetal }, { "machines_poutrelle", C_lVKSurfaceMetal }, { "machines_porte", C_lVKSurfaceMetal },
        { "machines_encarporte", C_lVKSurfaceMetal }, { "machines_pass", C_lVKSurfaceMetal }, { "machines_rampe", C_lVKSurfaceMetal },
        { "machines_clapet", C_lVKSurfaceMetal }, { "machines_ferforge", C_lVKSurfaceMetal }, { "bat_haut", C_lVKSurfaceMetal },
        { "bat_amiral_cok", C_lVKSurfaceMetal }, { "bat_amiral_reac", C_lVKSurfaceMetal }, { "bat_amiral_prou", C_lVKSurfaceMetal },
        { "petigalion_toyo", C_lVKSurfaceMetal }, { "petigalion_hublo", C_lVKSurfaceMetal }, { "tonneau_metal", C_lVKSurfaceMetal },
        { "grillage", C_lVKSurfaceMetal }, { "chaine01", C_lVKSurfaceMetal }, { "cage", C_lVKSurfaceMetal }, { "rhop_barreaux", C_lVKSurfaceMetal },
        { "morbide_grill", C_lVKSurfaceMetal }, { "freddox_", C_lVKSurfaceMetal }, { "piratesbire_b", C_lVKSurfaceMetal },
        { "piratesbire_corp", C_lVKSurfaceMetal }, { "piratesbire_face", C_lVKSurfaceMetal }, { "pir_gorille", C_lVKSurfaceMetal },
        { "smallpihoes", C_lVKSurfaceMetal }, { "smallpimains", C_lVKSurfaceMetal }, { "smallpibouche", C_lVKSurfaceMetal }, { "tallpi", C_lVKSurfaceMetal },
        { "pirate_tresor", C_lVKSurfaceMetal }, { "ptiz_cour_", C_lVKSurfaceMetal },
        { "eau_vapeur", C_lVKSurfaceOther }, { "eau_bouillon", C_lVKSurfaceOther },
        { "eau_eau_", C_lVKSurfaceWater }, { "eau_", C_lVKSurfaceWet }, { "eau1_", C_lVKSurfaceWater }, { "eau2_", C_lVKSurfaceWater },
        { "cine_eau2", C_lVKSurfaceWater }, { "foret_eau_", C_lVKSurfaceWater }, { "marais_eau", C_lVKSurfaceWater }, { "morbie_pass", C_lVKSurfaceWet },
        { "beach_roche_ss", C_lVKSurfaceWet }, { "fond02", C_lVKSurfaceWet }
    };
    const char *szName = _p_stTexture->szFileName, *szAt;
    size_t i;

    for ( szAt = szName ; *szAt != 0 ; szAt++ )
    {
        if ( *szAt == '\\' || *szAt == '/' )
        {
            szName = szAt + 1;
        }
    }
    for ( i = 0 ; i < sizeof(s_a_stName) / sizeof(s_a_stName[0]) ; i++ )
    {
        if ( SDL_strncasecmp(szName, s_a_stName[i].szName, SDL_strlen(s_a_stName[i].szName)) == 0 )
        {
            return s_a_stName[i].lSurface;
        }
    }
    return C_lVKSurfaceOther;
}

/* of a thousand of its texels or so; the key's colour (three bytes, NULL: none) is no light */
static void GLI_fn_vMeanOfTexture(GLI_tdstVKTexture *_p_stTexture, const unsigned char *_p_ucTexel, long _lNbTexels, const unsigned char *_p_ucKey)
{
    unsigned long a3_ulSum[3] = { 0, 0, 0 };
    long lStep = _lNbTexels > 1024 ? _lNbTexels / 1024 | 1 : 1, lNb = 0, i, k;

    for ( i = 0 ; i < _lNbTexels ; i += lStep, lNb++ )
    {
        const unsigned char *p_ucAt = _p_ucTexel + 4 * i;

        if ( _p_ucKey != NULL && memcmp(p_ucAt, _p_ucKey, 3) == 0 )
        {
            continue;
        }
        for ( k = 0 ; k < 3 ; k++ )
        {
            a3_ulSum[k] += (unsigned long)p_ucAt[k] * (_p_stTexture->bAlphaFormat ? p_ucAt[3] : 255u);
        }
    }
    for ( k = 0 ; k < 3 ; k++ )
    {
        _p_stTexture->a3_xMean[k] = lNb > 0 ? (float)a3_ulSum[k] / (65025.0f * (float)lNb) : 0.0f;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description : every texture the engine has read, into an image (Direct3D 6: a surface
                per texture in the selected format, its mip levels, then Load into the
                device)
 ----------------------------------------------------------------------------------------
 */
void __cdecl
GLI_VK_DRV_vDownLoadTextures(long bRestore, long lTextureMode, int bReloading)
{
    tdstGliCaps *p_stCaps = &GLI_g_stCaps;
    unsigned long ulProgressStep = (unsigned long)GLI_gs_lNumberOfTextureToCreate / 10;
    unsigned long ulProgressNext = ulProgressStep;
    long bUseMipMap = (p_stCaps->ulTextureCaps & E_TEX_SupportMipMap) != 0;
    long lSlot;

    (void)bRestore;
    (void)lTextureMode;     /* where the Direct3D 6 driver puts its surfaces */

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return;
    }
    PRF_fn_vStartChrono(PRF_C_ulFctDrvTexture, PRF_C_pvMisc);

    for ( lSlot = 0 ; lSlot < C_lNbSlots ; lSlot++ )
    {
        unsigned char *p_ucTexture;
        GLI_tdstVKTexture *p_stVKTexture;
        tdstPixelFormat stFormat;
        unsigned int *p_ulTexels;
        long lWidth, lHeight, lLevels, lLevel;
        unsigned char *p_ucColorTable = NULL;

        if ( GLI_gs_aDEFTableOfTextureMemoryChannels[lSlot] == C_ulSlotEmpty )
        {
            continue;
        }
        p_ucTexture = (unsigned char *)GLI_gs_aDEFTableOfTextureAlreadyRead[lSlot];
        if ( p_ucTexture == NULL )
        {
            continue;
        }

        GLI_xLoadTextureInTexelField((struct GLI_tdstTexture_ *)p_ucTexture, GLI_gs_p_ConvertBufferMipMapping, bReloading);

        GLI_vSelectPixelFormatForTexture(M_TexUL(p_ucTexture, C_lTexCaps), &stFormat);
        lWidth = M_TexUW(p_ucTexture, C_lTexWidth);
        lHeight = M_TexUW(p_ucTexture, C_lTexHeight);
        lLevels = (bUseMipMap && *(long *)(p_ucTexture + C_lTexNbLod) != 0)
                  ? *(long *)(p_ucTexture + C_lTexNbLod) : 0;
        if ( M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexPaletteTexture )
        {
            p_ucColorTable = *(unsigned char **)(p_ucTexture + C_lTexColorTable);
        }

        p_stVKTexture = (GLI_tdstVKTexture *)malloc(sizeof(GLI_tdstVKTexture));
        if ( p_stVKTexture == NULL )
        {
            GLI_vTextureLoadError(p_ucTexture, 0, "Create surface failed");
            continue;
        }
        memset(p_stVKTexture, 0, sizeof(*p_stVKTexture));
        if ( !GLI_fn_bCreateTextureImage(p_stVKTexture, lWidth, lHeight, lLevels + 1)
             || !GLI_fn_bBeginTextureUpload(p_stVKTexture, lLevels + 1) )
        {
            GLI_fn_vDestroyTextureImage(p_stVKTexture);
            free(p_stVKTexture);
            GLI_vTextureLoadError(p_ucTexture, 0, "Create surface failed");
            continue;
        }
        p_stVKTexture->bAlphaFormat = stFormat.ulAMask != 0;
        p_stVKTexture->bColorKey = (M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexNZTexture) != 0;
        p_stVKTexture->bMipMaps = lLevels != 0;

        p_ulTexels = (unsigned int *)GLI_fn_p_vTextureUploadLevel(p_stVKTexture, 0, lWidth, lHeight);
        if ( p_ulTexels != NULL )
        {
            GLI_fn_vConvertTextureLevel(*(unsigned int **)(p_ucTexture + C_lTexBitmap), p_ulTexels, lWidth,
                                        lHeight, &stFormat, p_ucTexture);
        }
        GLI_fn_vMeanOfTexture(p_stVKTexture, *(const unsigned char **)(p_ucTexture + C_lTexBitmap), lWidth * lHeight,
                              p_stVKTexture->bColorKey ? p_ucTexture + C_lTexChromaKey : NULL);
        p_stVKTexture->lSurface = GLI_fn_lSurfaceOfTexture((const struct GLI_tdstTexture_ *)p_ucTexture);

        /* mip levels: the engine halves its conversion buffer in place, level by level */
        for ( lLevel = 1 ; lLevel <= lLevels ; lLevel++ )
        {
            if ( p_ucColorTable != NULL )
            {
                GLI_vDivideBitmapSurfaceBy2Palette(GLI_gs_p_ConvertBufferMipMapping, p_ucColorTable, lHeight, lWidth);
            }
            else if ( M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexNZTexture )
            {
                GLI_vDivideBitmapSurfaceBy2NonZero(GLI_gs_p_ConvertBufferMipMapping, GLI_gs_p_ConvertBufferMipMapping,
                                                    lHeight, lWidth, M_TexUL(p_ucTexture, C_lTexChromaKey));
            }
            else
            {
                GLI_vDivideBitmapSurfaceBy2(GLI_gs_p_ConvertBufferMipMapping, GLI_gs_p_ConvertBufferMipMapping,
                                             lHeight, lWidth);
            }
            lWidth = lWidth > 1 ? lWidth >> 1 : 1;
            lHeight = lHeight > 1 ? lHeight >> 1 : 1;
            p_ulTexels = (unsigned int *)GLI_fn_p_vTextureUploadLevel(p_stVKTexture, lLevel, lWidth, lHeight);
            if ( p_ulTexels != NULL )
            {
                GLI_fn_vConvertTextureLevel((const unsigned int *)GLI_gs_p_ConvertBufferMipMapping, p_ulTexels,
                                            lWidth, lHeight, &stFormat, p_ucTexture);
            }
        }
        GLI_fn_vEndTextureUpload(p_stVKTexture, lLevels + 1);

        *(GLI_tdstVKTexture **)(p_ucTexture + C_lTexSpecParam) = p_stVKTexture;
        M_TexI(p_ucTexture, C_lTexAvailable) = 1;

        if ( (unsigned long)lSlot >= ulProgressNext )
        {
            /* the loading bar is drawn with what is uploaded so far */
            GLI_fn_vFlushTextureUploads();
            VIG_fn_vAddToProgressBar(1);
            ulProgressNext += ulProgressStep;
        }
    }
    GLI_fn_vFlushTextureUploads();
    PRF_fn_vStopChrono(PRF_C_ulFctDrvTexture, PRF_C_pvMisc);
}

void __cdecl GLI_VK_DRV_vUnLoadTextures(void)
{
    long lSlot;

    GLI_VK_fn_vSetTexture(0, NULL);
    /* the frame recorded so far may draw with them: done first */
    GLI_fn_vFinishRecordedWork();
    for ( lSlot = 0 ; lSlot < C_lNbSlots ; lSlot++ )
    {
        unsigned char *p_ucTexture;
        GLI_tdstVKTexture *p_stVKTexture;

        if ( GLI_gs_aDEFTableOfTextureMemoryChannels[lSlot] == C_ulSlotEmpty )
        {
            continue;
        }
        p_ucTexture = (unsigned char *)GLI_gs_aDEFTableOfTextureAlreadyRead[lSlot];
        if ( p_ucTexture == NULL || M_TexI(p_ucTexture, C_lTexAvailable) == 0 )
        {
            continue;
        }
        p_stVKTexture = *(GLI_tdstVKTexture **)(p_ucTexture + C_lTexSpecParam);
        if ( p_stVKTexture != NULL )
        {
            if ( GLI_g_hVKDevice != VK_NULL_HANDLE )
            {
                GLI_fn_vDestroyTextureImage(p_stVKTexture);
            }
            free(p_stVKTexture);
            *(GLI_tdstVKTexture **)(p_ucTexture + C_lTexSpecParam) = NULL;
            M_TexI(p_ucTexture, C_lTexAvailable) = 0;
        }
    }
}
