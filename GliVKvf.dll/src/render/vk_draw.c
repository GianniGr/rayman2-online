/*
 ----------------------------------------------------------------------------------------
  vk_draw.c : rendering of the Vulkan driver.

  The Direct3D 6 driver draws pre-transformed vertices (GLI_tdstTLVertex: screen x, y, z,
  rhw, colour, specular with the fog factor in its alpha, u, v) as triangle and line lists,
  under a few render and texture-stage states. Its device-independent files reach the device
  only through GLI_DRV_M_SetRenderState, _SetTextureStageState, _SetTexture and
  _DrawPrimitive (GliDX6vf_State.h). This file is the Vulkan branch of those four, as
  ogl_draw.c is the OpenGL one: it keeps the states as the device does, and records each list
  under them into the frame's command buffer.

  State mapping (the states the Direct3D 6 driver sets), as the OpenGL driver's:
    ZENABLE / ZWRITEENABLE / ZFUNC          depth test, write, compare op (dynamic states)
    ALPHABLENDENABLE / SRCBLEND / DESTBLEND blending (in the pipeline: one per combination,
                                            made on first use, with the primitive type)
    ALPHATESTENABLE / ALPHAFUNC / ALPHAREF  discard in the fragment shader (push constants)
    COLORKEYENABLE                          discard of key texels (alpha 0, see tex_convert.c)
    FOGENABLE / FOGCOLOR                    vertex fog: specular alpha mixes the fog colour
    COLOROP / ALPHAOP (stage 0)             SELECTARG1 (texture), MODULATE (texture * diffuse)
    ADDRESSU / ADDRESSV                     one sampler per wrap / clamp pair
    CULLMODE (none), DITHERENABLE, SPECULARENABLE (off), filters (linear): fixed

  Frames: two in flight, each with its command buffer, fence and a ring of host-visible
  buffers for the vertices and the bitmap texels it draws. A frame opens on the first thing
  drawn after a present (swapchain image acquired, colour cleared to black and depth to 0),
  and is presented at the flip. The frame is drawn into a colour target of the driver's own
  at the render extent (the swapchain's times the engine's render scale) and copied into the
  swapchain image at the flip: an exact copy at the same size, else a linear-filtered blit
  (above the window's size: supersampling; 2x averages each 2x2 block). With anti-aliasing
  the frame is drawn into a multisampled image (and depth) resolved into the target at the
  end of each rendering. A list under the same states and primitive type as the one
  before, whose vertices follow it in the ring, extends that draw (the OpenGL driver's batching:
  same triangles in the same order under the same states). Depth: 16 bits, Direct3D's [0, 1]
  (Vulkan's own), cleared to 0 with a GEQUAL test.
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"
#include "GliDX6vf/GLI_HwShared.h"
#include "GliDX6vf/GLI_DX6Constants.h"
#include "GLI/hwdrv_st.h"
#include "GLI/Specif/GLI_Drivers.h"

#include <SDL3/SDL.h>
#include "PRF.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The shaders (GliVKvf.dll/shaders) as SPIR-V: gs_a_ulTLVertexShader, gs_a_ulTLFragmentShader */
#include "GliVKvf/GLI_Shaders.h"

/* Render states kept as the device keeps them, by state number */
#define C_lNbRenderStates   0x100
#define C_lNbStageStates    0x20

#define C_lNbFrames         C_lVKNbFrames   /* frames in flight */
#define C_lNbChunks         32          /* ring buffers of a frame */
#define C_ulChunkSize       0x200000u   /* their least size (2 MB: some 65,000 vertices) */
#define C_lNbSwapImages     8
#define C_lNbPipelines      128
#define C_eDepthFormat      VK_FORMAT_D16_UNORM
#define C_ulVertexSize      ((VkDeviceSize)sizeof(GLI_tdstTLVertex))
#define C_ulHwDataSize      0x1000000u  /* a frame's per-draw data of the resident elements */
#define C_ulHwDrawRange     0x10000u    /* the most one draw reads (2500 points of an object) */
#define C_ulHwCheckBytes    256u        /* the lighting check's counts, at the start of the data */

/* sampler of an address mode pair: bit 1 U clamps, bit 0 V clamps */
#define C_lAddressClampClamp 3

/* The fragment and vertex shaders' push constants (GLI_TLVertex.*: GLI_tdstPush) */
typedef struct GLI_tdstVKPush_
{
    float a_xFogColor[4];
    float xScreenWidth;
    float xScreenHeight;
    float xAlphaRef;
    int   iHasTexture;
    int   iAlphaFormat;
    int   iColorOp;
    int   iAlphaOp;
    int   iColorKey;
    int   iAlphaTest;
    int   iFog;
} GLI_tdstVKPush;

typedef struct GLI_tdstVKChunk_
{
    VkBuffer        hBuffer;
    VkDeviceMemory  hMemory;
    unsigned char  *p_ucData;
    VkDeviceSize    ulSize;
} GLI_tdstVKChunk;

typedef struct GLI_tdstVKFrame_
{
    VkCommandBuffer hCommands;
    VkFence         hFence;             /* signalled when the frame's last submission is done */
    VkSemaphore     hAcquired;          /* the swapchain image is ready */
    GLI_tdstVKChunk a_stChunk[C_lNbChunks];
    long            lChunk;             /* the chunk being filled */
    VkDeviceSize    ulUsed;             /* bytes of it used */
    VkBuffer        hHwBuffer;          /* the per-draw data of the resident elements' draws */
    VkDeviceMemory  hHwMemory;
    unsigned char  *p_ucHwData;
    VkDeviceSize    ulHwUsed;
    VkDescriptorSet hHwSet;
    VkQueryPool     hTimes;             /* its commands' start and end (R2_VK_FRAMETIMES) */
    double          dCpuTime, dWaitTime; /* its time on the CPU and waited for the GPU and the display, ms */
    long            lNbNewPipelines;    /* pipelines made while it was recorded */
    long            bHandedOver;     /* the modern renderer drew its world */
} GLI_tdstVKFrame;

typedef struct GLI_tdstVKPipeline_
{
    unsigned long   ulKey;
    VkPipeline      hPipeline;
} GLI_tdstVKPipeline;

/* the device states */
static DWORD gs_a_ulRenderState[C_lNbRenderStates];
static DWORD gs_a_ulStageState[C_lNbStageStates];
static GLI_tdstVKTexture *gs_p_stTexture = NULL;
long GLI_g_bVKWithheld = 0;             /* the engine's draws are left out (GLI_VK_fn_vWithholdDraws) */
void (*GLI_g_p_fn_vVKModernClose)(void) = NULL;
static long gs_bStatesChanged = 1;      /* a device state changed since the last draw started */

/* the screen the engine draws in (the client rect), the coordinate space of the vertices */
static float gs_xScreenWidth = 640.0f;
static float gs_xScreenHeight = 480.0f;

/* objects of the renderer */
static VkFormat              gs_eColorFormat = VK_FORMAT_UNDEFINED;
static VkColorSpaceKHR       gs_eColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
static VkCommandPool         gs_hCommandPool = VK_NULL_HANDLE;
static VkDescriptorSetLayout gs_hSetLayout = VK_NULL_HANDLE;
static VkDescriptorPool      gs_hDescriptorPool = VK_NULL_HANDLE;
static VkPipelineLayout      gs_hPipelineLayout = VK_NULL_HANDLE;
static VkShaderModule        gs_hVertexShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hFragmentShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hHwVertexShader = VK_NULL_HANDLE;   /* the resident elements' */
static VkDescriptorSetLayout gs_hHwSetLayout = VK_NULL_HANDLE;      /* their per-draw data */
static VkDescriptorPool      gs_hHwDescriptorPool = VK_NULL_HANDLE;
static long                  gs_bHwCheck = 0;        /* the lighting check (R2_VK_LIGHTCHECK) */
static unsigned long long    gs_a_ulHwCheck[7];      /* compared, differing, largest difference, skipped;
                                                       fog: compared, differing, largest difference */
static long                  gs_bScissorClipped = 0;    /* an element draw set the clip window */
/* the frames' times (R2_VK_FRAMETIMES=FILE, a measurement aid): a line per frame, its CPU time
   (from the end of the present before to its own submission, the waits taken out), the waits, its
   GPU time (ms; 0: no timestamps), the pipelines made in it and 1 where the modern renderer drew. Never waits for the vertical blank. */
static long                  gs_bFrameTimes = -1;       /* -1: not read yet */
static FILE                 *gs_p_stFrameTimes = NULL;
static Uint64                gs_ulFrameStart = 0;       /* the present before returned */
static Uint64                gs_ulFrameWaited = 0;
static long                  gs_lFramePipelines = 0;    /* gs_lNbPipelines at the frame's start */
static VkSampler             gs_a_hSampler[C_lVKNbSamplers];  /* address mode, then anisotropy */
static long                  gs_lAnisotropy;     /* this frame's samplers: C_lVKNbAddressModes x 0 to 4 */
static GLI_tdstVKPipeline    gs_a_stPipeline[C_lNbPipelines];
static long                  gs_lNbPipelines = 0;
static GLI_tdstVKFrame       gs_a_stFrame[C_lNbFrames];
static long                  gs_lFrame = 0;
static GLI_tdstVKTexture     gs_stWhite;         /* bound when a draw has no texture */
static GLI_tdstVKTexture     gs_stBitmap;        /* the bitmap blits' texture */
static long                  gs_bBitmapReady = 0;  /* it holds a bitmap, ready to sample */

/* the swapchain */
static VkSwapchainKHR   gs_hSwapchain = VK_NULL_HANDLE;
static VkExtent2D       gs_stExtent;
static VkPresentModeKHR gs_ePresentMode = VK_PRESENT_MODE_FIFO_KHR;
static VkPresentModeKHR gs_eWantedPresentMode = VK_PRESENT_MODE_FIFO_KHR;
static long             gs_bLowLatency = 0;        /* the swapchain holds the fewest images */
static long             gs_bWantedLowLatency = 0;
static uint64_t         gs_ulPresentId = 0;        /* the last present's id (VK_KHR_present_id) */
static long             gs_bPresentWaitFailed = 0; /* a wait failed: the frame's fence from then on */
static uint32_t         gs_ulNbImages = 0;
static VkImage          gs_a_hImage[C_lNbSwapImages];
static VkImageView      gs_a_hImageView[C_lNbSwapImages];   /* colour attachments, where the surface allows it */
static long             gs_bImagesDrawable = 0;
/* the frame's swapchain image as it was used last */
static VkImageLayout         gs_eImageLayout;
static VkPipelineStageFlags2 gs_ulImageStage;
static VkAccessFlags2        gs_ulImageAccess;
static VkSemaphore      gs_a_hRendered[C_lNbSwapImages];   /* the image's frame is drawn */
static long             gs_bSwapchainStale = 0;            /* made again before the next frame */
static VkImage          gs_hDepthImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hDepthMemory = VK_NULL_HANDLE;
static VkImageView      gs_hDepthView = VK_NULL_HANDLE;

/* the colour target the frame is drawn into, copied into the swapchain image at the flip */
#define C_lRenderScaleMax       200     /* % of the window, where the format can be blitted */
static long             gs_lRenderScaleLimit = 100;
static long             gs_lRenderScale = 100;  /* the % the target was made at */
static VkExtent2D       gs_stRenderExtent;
static VkImage          gs_hTargetImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hTargetMemory = VK_NULL_HANDLE;
static VkImageView      gs_hTargetView = VK_NULL_HANDLE;
static long             gs_bTargetIsImage = 0;     /* at the window's size: the swapchain's image itself, no copy */
/* anti-aliasing: the multisampled image drawn into, resolved into the target */
#define C_lSamplesMax           8
static long             gs_lSamplesLimit = 1;
static long             gs_lSamples = 1;        /* the count the images and pipelines were made with */
static VkImage          gs_hMultiImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hMultiMemory = VK_NULL_HANDLE;
static VkImageView      gs_hMultiView = VK_NULL_HANDLE;

/* the open frame */
static long     gs_bFrameOpen = 0;
static long     gs_bAcquireWaited = 0;  /* a submission of the frame waited for the image */
#define C_ulAcquireStages   (VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT)
static long     gs_bRendering = 0;      /* inside vkCmdBeginRendering */
/* what the frame's next rendering clears (C_lClear*): it starts with the first draw, as ending one
   and going on after it costs a whole screen's work on some devices */
#define C_lClearColor       1l
#define C_lClearDepth       2l
static long     gs_lClearWaiting = 0;
static float    gs_a4_xClearColor[4];
/* the bars around the world, asked for at the scene's start: drawn, with the states of that moment,
   when the rendering starts, which then may be after the modern renderer's */
static long     gs_bKeepingBars = 0;
static struct
{
    DWORD               ulCount;            /* 0: none kept */
    GLI_tdstTLVertex    a_stVertex[GLI_BLACK_POLYGON_MAX_VERTICES];
    DWORD               a_ulRenderState[C_lNbRenderStates], a_ulStageState[C_lNbStageStates];
    GLI_tdstVKTexture   *p_stTexture;
} gs_stBars;
static uint32_t gs_ulImage = 0;

/* what the frame's command buffer has bound (bValid 0: nothing known) */
static struct
{
    long            bValid;
    unsigned long   ulPipeline;
    VkBool32        bDepthTest;
    VkBool32        bDepthWrite;
    VkCompareOp     eDepthOp;
    VkDescriptorSet hSet;
    VkBuffer        hVertexBuffer;
    GLI_tdstVKPush  stPush;
} gs_stBound;

/* the draw being extended */
static struct
{
    long        bOpen;
    DWORD       ulType;
    VkBuffer    hBuffer;
    VkDeviceSize ulEnd;                 /* where its vertices end in the buffer */
    uint32_t    ulFirst;
    uint32_t    ulCount;
} gs_stDraw;

#if defined(USE_PROFILER)
/* draws and vertices of the frame, plotted at each present */
static long gs_lNbDraws = 0;
static long gs_lNbVertices = 0;
#endif /* USE_PROFILER */

static long fn_bBeginFrame(void);
static void fn_vDestroyTarget(void);

/*
 ----------------------------------------------------------------------------------------
  Description : helpers
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vVKImageBarrier(VkCommandBuffer hCommands, VkImage hImage, VkImageAspectFlags ulAspect,
                                    VkImageLayout eOld, VkImageLayout eNew,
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
    stBarrier.subresourceRange.aspectMask = ulAspect;
    stBarrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    stBarrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    stInfo.imageMemoryBarrierCount = 1;
    stInfo.pImageMemoryBarriers = &stBarrier;
    M_VK(CmdPipelineBarrier2)(hCommands, &stInfo);
}

/* an image in device memory and its view */
long __cdecl GLI_fn_bCreateVKImage(VkFormat eFormat, VkImageUsageFlags ulUsage, VkImageAspectFlags ulAspect,
                                   long lWidth, long lHeight, long lNbLevels, long lNbSamples,
                                   VkImage *p_hImage, VkDeviceMemory *p_hMemory, VkImageView *p_hView)
{
    VkImageCreateInfo stInfo;
    VkImageViewCreateInfo stView;
    VkMemoryRequirements stNeeds;
    VkMemoryAllocateInfo stAlloc;
    long lType;

    *p_hImage = VK_NULL_HANDLE;
    *p_hMemory = VK_NULL_HANDLE;
    *p_hView = VK_NULL_HANDLE;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    stInfo.imageType = VK_IMAGE_TYPE_2D;
    stInfo.format = eFormat;
    stInfo.extent.width = (uint32_t)lWidth;
    stInfo.extent.height = (uint32_t)lHeight;
    stInfo.extent.depth = 1;
    stInfo.mipLevels = (uint32_t)lNbLevels;
    stInfo.arrayLayers = 1;
    stInfo.samples = (VkSampleCountFlagBits)lNbSamples;
    stInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    stInfo.usage = ulUsage;
    stInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    stInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if ( M_VK(CreateImage)(GLI_g_hVKDevice, &stInfo, NULL, p_hImage) != VK_SUCCESS )
    {
        *p_hImage = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(GetImageMemoryRequirements)(GLI_g_hVKDevice, *p_hImage, &stNeeds);
    lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if ( lType < 0 )
    {
        lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits, 0);
    }
    memset(&stAlloc, 0, sizeof(stAlloc));
    stAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    stAlloc.allocationSize = stNeeds.size;
    stAlloc.memoryTypeIndex = (uint32_t)lType;
    if ( lType < 0 || M_VK(AllocateMemory)(GLI_g_hVKDevice, &stAlloc, NULL, p_hMemory) != VK_SUCCESS )
    {
        M_VK(DestroyImage)(GLI_g_hVKDevice, *p_hImage, NULL);
        *p_hImage = VK_NULL_HANDLE;
        *p_hMemory = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(BindImageMemory)(GLI_g_hVKDevice, *p_hImage, *p_hMemory, 0);
    memset(&stView, 0, sizeof(stView));
    stView.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    stView.image = *p_hImage;
    stView.viewType = VK_IMAGE_VIEW_TYPE_2D;
    stView.format = eFormat;
    stView.subresourceRange.aspectMask = ulAspect;
    stView.subresourceRange.levelCount = (uint32_t)lNbLevels;
    stView.subresourceRange.layerCount = 1;
    if ( M_VK(CreateImageView)(GLI_g_hVKDevice, &stView, NULL, p_hView) != VK_SUCCESS )
    {
        M_VK(DestroyImage)(GLI_g_hVKDevice, *p_hImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, *p_hMemory, NULL);
        *p_hImage = VK_NULL_HANDLE;
        *p_hMemory = VK_NULL_HANDLE;
        *p_hView = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

/* the textures' slots taken */
static unsigned char gs_a_bTextureSlot[C_lVKNbTextureSlots];
static unsigned long gs_ulTextureSerial = 0;

static void fn_vFreeTextureSlot(GLI_tdstVKTexture *p_stTexture)
{
    if ( p_stTexture->ulSerial != 0 && p_stTexture->lSlot >= 0 )
    {
        gs_a_bTextureSlot[p_stTexture->lSlot] = 0;
    }
    p_stTexture->lSlot = -1;
    p_stTexture->ulSerial = 0;
}

static void fn_vTakeTextureSlot(GLI_tdstVKTexture *p_stTexture)
{
    long lSlot;

    p_stTexture->lSlot = -1;
    p_stTexture->ulSerial = ++gs_ulTextureSerial;
    for ( lSlot = 0 ; lSlot < C_lVKNbTextureSlots ; lSlot++ )
    {
        if ( !gs_a_bTextureSlot[lSlot] )
        {
            gs_a_bTextureSlot[lSlot] = 1;
            p_stTexture->lSlot = lSlot;
            return;
        }
    }
}

long __cdecl GLI_fn_bCreateTextureImage(GLI_tdstVKTexture *p_stTexture, long lWidth, long lHeight, long lLevels)
{
    memset(p_stTexture->a_hSet, 0, sizeof(p_stTexture->a_hSet));
    p_stTexture->lWidth = lWidth;
    p_stTexture->lHeight = lHeight;
    fn_vTakeTextureSlot(p_stTexture);
    return GLI_fn_bCreateVKImage(VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                 VK_IMAGE_ASPECT_COLOR_BIT, lWidth, lHeight, lLevels, 1,
                                 &p_stTexture->hImage, &p_stTexture->hMemory, &p_stTexture->hView);
}

void __cdecl GLI_fn_vDestroyTextureImage(GLI_tdstVKTexture *p_stTexture)
{
    GLI_fn_vFreeTextureSets(p_stTexture);
    fn_vFreeTextureSlot(p_stTexture);
    if ( p_stTexture->hView != VK_NULL_HANDLE )
        M_VK(DestroyImageView)(GLI_g_hVKDevice, p_stTexture->hView, NULL);
    if ( p_stTexture->hImage != VK_NULL_HANDLE )
        M_VK(DestroyImage)(GLI_g_hVKDevice, p_stTexture->hImage, NULL);
    if ( p_stTexture->hMemory != VK_NULL_HANDLE )
        M_VK(FreeMemory)(GLI_g_hVKDevice, p_stTexture->hMemory, NULL);
    p_stTexture->hView = VK_NULL_HANDLE;
    p_stTexture->hImage = VK_NULL_HANDLE;
    p_stTexture->hMemory = VK_NULL_HANDLE;
}

VkSampler __cdecl GLI_fn_hGetVKSampler(long lSampler)
{
    return gs_a_hSampler[lSampler];
}

VkDescriptorSet __cdecl GLI_fn_hGetTextureSet(GLI_tdstVKTexture *p_stTexture, long lAddressMode)
{
    long lSampler = gs_lAnisotropy + lAddressMode;

    if ( p_stTexture->a_hSet[lSampler] == VK_NULL_HANDLE )
    {
        VkDescriptorSetAllocateInfo stAlloc;
        VkDescriptorImageInfo stImage;
        VkWriteDescriptorSet stWrite;

        memset(&stAlloc, 0, sizeof(stAlloc));
        stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        stAlloc.descriptorPool = gs_hDescriptorPool;
        stAlloc.descriptorSetCount = 1;
        stAlloc.pSetLayouts = &gs_hSetLayout;
        if ( M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &p_stTexture->a_hSet[lSampler]) != VK_SUCCESS )
        {
            p_stTexture->a_hSet[lSampler] = VK_NULL_HANDLE;
            return gs_stWhite.a_hSet[0];
        }
        stImage.sampler = gs_a_hSampler[lSampler];
        stImage.imageView = p_stTexture->hView;
        stImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = p_stTexture->a_hSet[lSampler];
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        stWrite.pImageInfo = &stImage;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
    }
    return p_stTexture->a_hSet[lSampler];
}

void __cdecl GLI_fn_vFreeTextureSets(GLI_tdstVKTexture *p_stTexture)
{
    long i;

    for ( i = 0 ; i < C_lVKNbSamplers ; i++ )
    {
        if ( p_stTexture->a_hSet[i] != VK_NULL_HANDLE && gs_hDescriptorPool != VK_NULL_HANDLE )
        {
            M_VK(FreeDescriptorSets)(GLI_g_hVKDevice, gs_hDescriptorPool, 1, &p_stTexture->a_hSet[i]);
        }
        p_stTexture->a_hSet[i] = VK_NULL_HANDLE;
    }
}

/* bytes in the frame's ring, aligned on a vertex (so that lists that follow one another can
   be drawn as one); NULL when no memory can be had */
static unsigned char *fn_p_ucAllocFrameBytes(VkDeviceSize ulBytes, VkBuffer *p_hBuffer, VkDeviceSize *p_ulOffset)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    GLI_tdstVKChunk *p_stChunk = &p_stFrame->a_stChunk[p_stFrame->lChunk];
    VkDeviceSize ulOffset;

    ulOffset = (p_stFrame->ulUsed + C_ulVertexSize - 1) / C_ulVertexSize * C_ulVertexSize;
    if ( p_stChunk->hBuffer == VK_NULL_HANDLE || ulOffset + ulBytes > p_stChunk->ulSize )
    {
        if ( p_stChunk->hBuffer != VK_NULL_HANDLE )
        {
            if ( p_stFrame->lChunk + 1 >= C_lNbChunks )
            {
                return NULL;
            }
            p_stFrame->lChunk++;
            p_stChunk++;
        }
        if ( p_stChunk->hBuffer != VK_NULL_HANDLE && p_stChunk->ulSize < ulBytes )
        {
            /* too small for this: made again larger (the frame's fence was waited for) */
            M_VK(DestroyBuffer)(GLI_g_hVKDevice, p_stChunk->hBuffer, NULL);
            M_VK(FreeMemory)(GLI_g_hVKDevice, p_stChunk->hMemory, NULL);
            p_stChunk->hBuffer = VK_NULL_HANDLE;
        }
        if ( p_stChunk->hBuffer == VK_NULL_HANDLE )
        {
            VkDeviceSize ulSize = ulBytes > C_ulChunkSize ? ulBytes : C_ulChunkSize;
            void *p_vData;

            if ( !GLI_fn_bCreateVKBuffer(ulSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                         &p_stChunk->hBuffer, &p_stChunk->hMemory, &p_vData) )
            {
                return NULL;
            }
            p_stChunk->p_ucData = (unsigned char *)p_vData;
            p_stChunk->ulSize = ulSize;
        }
        ulOffset = 0;
    }
    p_stFrame->ulUsed = ulOffset + ulBytes;
    *p_hBuffer = p_stChunk->hBuffer;
    *p_ulOffset = ulOffset;
    return p_stChunk->p_ucData + ulOffset;
}

/*
 ----------------------------------------------------------------------------------------
  Description : pipelines: one per blend combination and primitive type, made on first use
 ----------------------------------------------------------------------------------------
 */
#define C_ulKeyBlend    0x100ul
#define C_ulKeyLines    0x200ul
#define C_ulKeyHw       0x400ul     /* a resident element's draw (vk_hw.c) */
#define C_ulKeyCullBack 0x800ul     /* its faces of negative screen area culled */
#define C_ulKeyCullFront 0x1000ul   /* its faces of positive screen area culled */

static VkBlendFactor fn_eBlendFactor(unsigned long ulD3DBlend)
{
    switch ( ulD3DBlend )
    {
    case 1:  return VK_BLEND_FACTOR_ZERO;
    case 2:  return VK_BLEND_FACTOR_ONE;
    case 3:  return VK_BLEND_FACTOR_SRC_COLOR;
    case 4:  return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case 5:  return VK_BLEND_FACTOR_SRC_ALPHA;
    case 6:  return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case 7:  return VK_BLEND_FACTOR_DST_ALPHA;
    case 8:  return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case 9:  return VK_BLEND_FACTOR_DST_COLOR;
    case 10: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    default: return VK_BLEND_FACTOR_ONE;
    }
}

static VkPipeline fn_hCreatePipeline(unsigned long ulKey)
{
    static const VkDynamicState a_eDynamic[] =
    {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE, VK_DYNAMIC_STATE_DEPTH_COMPARE_OP
    };
    VkPipelineShaderStageCreateInfo a_stStage[2];
    VkVertexInputBindingDescription a_stBinding[2];
    VkVertexInputAttributeDescription a_stAttribute[7];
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
    VkPipeline hPipeline = VK_NULL_HANDLE;

    memset(a_stStage, 0, sizeof(a_stStage));
    a_stStage[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a_stStage[0].module = gs_hVertexShader;
    a_stStage[0].pName = "main";
    a_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a_stStage[1].module = gs_hFragmentShader;
    a_stStage[1].pName = "main";

    a_stBinding[0].binding = 0;
    a_stBinding[0].stride = (uint32_t)C_ulVertexSize;
    a_stBinding[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    a_stAttribute[0].location = 0;
    a_stAttribute[0].binding = 0;
    a_stAttribute[0].format = VK_FORMAT_R32G32B32A32_SFLOAT;
    a_stAttribute[0].offset = (uint32_t)offsetof(GLI_tdstTLVertex, sx);
    a_stAttribute[1].location = 1;
    a_stAttribute[1].binding = 0;
    a_stAttribute[1].format = VK_FORMAT_R8G8B8A8_UNORM;
    a_stAttribute[1].offset = (uint32_t)offsetof(GLI_tdstTLVertex, color);
    a_stAttribute[2].location = 2;
    a_stAttribute[2].binding = 0;
    a_stAttribute[2].format = VK_FORMAT_R8G8B8A8_UNORM;
    a_stAttribute[2].offset = (uint32_t)offsetof(GLI_tdstTLVertex, specular);
    a_stAttribute[3].location = 3;
    a_stAttribute[3].binding = 0;
    a_stAttribute[3].format = VK_FORMAT_R32G32_SFLOAT;
    a_stAttribute[3].offset = (uint32_t)offsetof(GLI_tdstTLVertex, tu);
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    stVertexInput.vertexBindingDescriptionCount = 1;
    stVertexInput.pVertexBindingDescriptions = a_stBinding;
    stVertexInput.vertexAttributeDescriptionCount = 4;
    stVertexInput.pVertexAttributeDescriptions = a_stAttribute;
    if ( ulKey & C_ulKeyHw )
    {
        /* a resident element's vertex (vk_hw.c): position, normal, UV, tangent, point */
        static const VkFormat a_eFormat[5] = { VK_FORMAT_R32G32B32_SFLOAT, VK_FORMAT_R32G32B32_SFLOAT,
                                               VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT,
                                               VK_FORMAT_R32_UINT };
        static const uint32_t a_ulOffset[5] = { 0, 12, 24, 32, 48 };
        long lAttribute;

        a_stStage[0].module = gs_hHwVertexShader;
        a_stBinding[0].stride = (uint32_t)GLI_C_ulHwVertexBytes;
        for ( lAttribute = 0 ; lAttribute < 5 ; lAttribute++ )
        {
            a_stAttribute[lAttribute].location = (uint32_t)lAttribute;
            a_stAttribute[lAttribute].binding = 0;
            a_stAttribute[lAttribute].format = a_eFormat[lAttribute];
            a_stAttribute[lAttribute].offset = a_ulOffset[lAttribute];
        }
        /* binding 1: a morph's end element (its point and normal), the start's for any other draw */
        a_stBinding[1] = a_stBinding[0];
        a_stBinding[1].binding = 1;
        for ( lAttribute = 5 ; lAttribute < 7 ; lAttribute++ )
        {
            a_stAttribute[lAttribute].location = (uint32_t)lAttribute;
            a_stAttribute[lAttribute].binding = 1;
            a_stAttribute[lAttribute].format = VK_FORMAT_R32G32B32_SFLOAT;
            a_stAttribute[lAttribute].offset = a_ulOffset[lAttribute - 5];
        }
        stVertexInput.vertexBindingDescriptionCount = 2;
        stVertexInput.vertexAttributeDescriptionCount = 7;
    }

    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = (ulKey & C_ulKeyLines) ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewport.viewportCount = 1;
    stViewport.scissorCount = 1;
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.cullMode = VK_CULL_MODE_NONE;
    stRaster.frontFace = VK_FRONT_FACE_CLOCKWISE;
    if ( ulKey & (C_ulKeyCullBack | C_ulKeyCullFront) )
    {
        /* Vulkan's signed area has the sign of the PC branch's screen cross product (both in
           the screen's pixels, y down): positive is counter-clockwise */
        stRaster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        stRaster.cullMode = (ulKey & C_ulKeyCullBack) ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_FRONT_BIT;
    }
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = (VkSampleCountFlagBits)gs_lSamples;
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    stDepth.depthCompareOp = VK_COMPARE_OP_ALWAYS;      /* dynamic, as test and write */

    /* the target's alpha is not shown and keeps its clear value 1 (as a GL default framebuffer
       without alpha reads 1): colour channels only */
    memset(&stBlendAttachment, 0, sizeof(stBlendAttachment));
    stBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
    if ( ulKey & C_ulKeyBlend )
    {
        stBlendAttachment.blendEnable = VK_TRUE;
        stBlendAttachment.srcColorBlendFactor = fn_eBlendFactor((ulKey >> 4) & 0xf);
        stBlendAttachment.dstColorBlendFactor = fn_eBlendFactor(ulKey & 0xf);
        stBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        stBlendAttachment.srcAlphaBlendFactor = stBlendAttachment.srcColorBlendFactor;
        stBlendAttachment.dstAlphaBlendFactor = stBlendAttachment.dstColorBlendFactor;
        stBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    memset(&stBlend, 0, sizeof(stBlend));
    stBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    stBlend.attachmentCount = 1;
    stBlend.pAttachments = &stBlendAttachment;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = (uint32_t)(sizeof(a_eDynamic) / sizeof(a_eDynamic[0]));
    stDynamic.pDynamicStates = a_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.colorAttachmentCount = 1;
    stRendering.pColorAttachmentFormats = &gs_eColorFormat;
    stRendering.depthAttachmentFormat = C_eDepthFormat;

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
    stInfo.layout = gs_hPipelineLayout;
    if ( M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &hPipeline) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: pipeline %03lx failed", ulKey);
        return VK_NULL_HANDLE;
    }
    return hPipeline;
}

static void fn_vDestroyPipelines(void)
{
    long i;

    for ( i = 0 ; i < gs_lNbPipelines ; i++ )
    {
        if ( gs_a_stPipeline[i].hPipeline != VK_NULL_HANDLE )
            M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_a_stPipeline[i].hPipeline, NULL);
    }
    gs_lNbPipelines = 0;
    gs_stBound.bValid = 0;
}

static VkPipeline fn_hGetPipeline(unsigned long ulKey)
{
    long i;

    for ( i = 0 ; i < gs_lNbPipelines ; i++ )
    {
        if ( gs_a_stPipeline[i].ulKey == ulKey )
        {
            return gs_a_stPipeline[i].hPipeline;
        }
    }
    if ( gs_lNbPipelines == C_lNbPipelines )
    {
        return VK_NULL_HANDLE;
    }
    gs_a_stPipeline[gs_lNbPipelines].ulKey = ulKey;
    gs_a_stPipeline[gs_lNbPipelines].hPipeline = fn_hCreatePipeline(ulKey);
    return gs_a_stPipeline[gs_lNbPipelines++].hPipeline;
}

/*
 ----------------------------------------------------------------------------------------
  Description : shaders, layouts, samplers, frames, the white and the bitmap textures
 ----------------------------------------------------------------------------------------
 */
static VkShaderModule fn_hCreateShader(const uint32_t *p_ulCode, size_t ulSize)
{
    VkShaderModuleCreateInfo stInfo;
    VkShaderModule hModule = VK_NULL_HANDLE;

    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stInfo.codeSize = ulSize;
    stInfo.pCode = p_ulCode;
    if ( M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stInfo, NULL, &hModule) != VK_SUCCESS )
    {
        return VK_NULL_HANDLE;
    }
    return hModule;
}

/* the colour format of the swapchain: 8 bits per channel without sRGB conversion (as the
   OpenGL drivers' default framebuffer) */
static void fn_vChooseColorFormat(void)
{
    VkSurfaceFormatKHR a_stFormat[32];
    uint32_t ulNbFormats = 32, i;

    gs_eColorFormat = VK_FORMAT_UNDEFINED;
    if ( M_VK(GetPhysicalDeviceSurfaceFormatsKHR)(GLI_g_hVKPhysicalDevice, GLI_g_hVKSurface, &ulNbFormats,
                                                 a_stFormat) < 0 || ulNbFormats == 0 )
    {
        return;
    }
    for ( i = 0 ; i < ulNbFormats ; i++ )
    {
        if ( (a_stFormat[i].format == VK_FORMAT_B8G8R8A8_UNORM || a_stFormat[i].format == VK_FORMAT_R8G8B8A8_UNORM)
             && a_stFormat[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR )
        {
            gs_eColorFormat = a_stFormat[i].format;
            gs_eColorSpace = a_stFormat[i].colorSpace;
            return;
        }
    }
    gs_eColorFormat = a_stFormat[0].format;
    gs_eColorSpace = a_stFormat[0].colorSpace;
}

/* each frame's buffer of the resident elements' per-draw data and its set (none: the
   elements are drawn by the PC branch) */
static void fn_vCreateHwData(void)
{
    VkDescriptorPoolSize a_stPoolSize[2];
    VkDescriptorBufferInfo stCheck;
    VkDescriptorPoolCreateInfo stPool;
    VkDescriptorSetAllocateInfo stAlloc;
    VkDescriptorBufferInfo stBuffer;
    VkWriteDescriptorSet stWrite;
    long i;

    a_stPoolSize[0].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
    a_stPoolSize[0].descriptorCount = C_lNbFrames;
    a_stPoolSize[1].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    a_stPoolSize[1].descriptorCount = C_lNbFrames;
    memset(&stPool, 0, sizeof(stPool));
    stPool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    stPool.maxSets = C_lNbFrames;
    stPool.poolSizeCount = 2;
    stPool.pPoolSizes = a_stPoolSize;
    if ( M_VK(CreateDescriptorPool)(GLI_g_hVKDevice, &stPool, NULL, &gs_hHwDescriptorPool) != VK_SUCCESS )
    {
        gs_hHwDescriptorPool = VK_NULL_HANDLE;
        return;
    }
    for ( i = 0 ; i < C_lNbFrames ; i++ )
    {
        GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[i];
        void *p_vData;

        if ( !GLI_fn_bCreateVKBuffer(C_ulHwDataSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &p_stFrame->hHwBuffer,
                                     &p_stFrame->hHwMemory, &p_vData) )
        {
            p_stFrame->hHwBuffer = VK_NULL_HANDLE;
            continue;
        }
        memset(&stAlloc, 0, sizeof(stAlloc));
        stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        stAlloc.descriptorPool = gs_hHwDescriptorPool;
        stAlloc.descriptorSetCount = 1;
        stAlloc.pSetLayouts = &gs_hHwSetLayout;
        if ( M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &p_stFrame->hHwSet) != VK_SUCCESS )
        {
            continue;
        }
        stBuffer.buffer = p_stFrame->hHwBuffer;
        stBuffer.offset = 0;
        stBuffer.range = C_ulHwDrawRange;
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = p_stFrame->hHwSet;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        stWrite.pBufferInfo = &stBuffer;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        stCheck.buffer = p_stFrame->hHwBuffer;
        stCheck.offset = 0;
        stCheck.range = C_ulHwCheckBytes;
        stWrite.dstBinding = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        stWrite.pBufferInfo = &stCheck;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        memset(p_vData, 0, C_ulHwCheckBytes);
        p_stFrame->p_ucHwData = (unsigned char *)p_vData;
    }
}

long __cdecl GLI_VK_fn_bInitRenderer(void)
{
    VkDescriptorSetLayoutBinding stBinding;
    VkDescriptorSetLayoutBinding a_stHwBinding[2];
    VkDescriptorSetLayoutCreateInfo stSetLayout;
    VkDescriptorSetLayout a_hSetLayout[2];
    VkDescriptorPoolSize stPoolSize;
    VkDescriptorPoolCreateInfo stPool;
    VkPushConstantRange stPush;
    VkPipelineLayoutCreateInfo stLayout;
    VkCommandPoolCreateInfo stCommandPool;
    VkCommandBufferAllocateInfo stCommands;
    VkFenceCreateInfo stFence;
    VkSemaphoreCreateInfo stSemaphore;
    VkSamplerCreateInfo stSampler;
    unsigned int ulWhite = 0xffffffffu;
    void *p_vTexels;
    long i;

    fn_vChooseColorFormat();
    if ( gs_eColorFormat == VK_FORMAT_UNDEFINED )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: no surface format");
        return 0;
    }
    /* another size than the window's needs the filtered blit into the swapchain's format */
    {
        VkFormatProperties stFormat;
        VkFormatFeatureFlags ulBlit = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT
                                      | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

        M_VK(GetPhysicalDeviceFormatProperties)(GLI_g_hVKPhysicalDevice, gs_eColorFormat, &stFormat);
        gs_lRenderScaleLimit = ((stFormat.optimalTilingFeatures & ulBlit) == ulBlit) ? C_lRenderScaleMax : 100;
        GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityRenderScale, gs_lRenderScaleLimit);
    }
    /* anti-aliasing: the most samples both the colour and the depth attachments take */
    {
        VkSampleCountFlags ulCounts = GLI_g_stVKDeviceProperties.limits.framebufferColorSampleCounts
                                      & GLI_g_stVKDeviceProperties.limits.framebufferDepthSampleCounts;

        for ( gs_lSamplesLimit = C_lSamplesMax ; gs_lSamplesLimit > 1 && !(ulCounts & (VkSampleCountFlags)gs_lSamplesLimit) ; )
        {
            gs_lSamplesLimit /= 2;
        }
        GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityAntiAliasing, gs_lSamplesLimit);
    }
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityModern, GLI_g_bVKModern ? 1 : 0);
    gs_hVertexShader = fn_hCreateShader(gs_a_ulTLVertexShader, sizeof(gs_a_ulTLVertexShader));
    gs_hFragmentShader = fn_hCreateShader(gs_a_ulTLFragmentShader, sizeof(gs_a_ulTLFragmentShader));
    /* the lighting check: the shader that compares its lighting with the CPU's */
    gs_bHwCheck = SDL_getenv("R2_VK_LIGHTCHECK") != NULL && GLI_g_bVKVertexStores;
    memset(gs_a_ulHwCheck, 0, sizeof(gs_a_ulHwCheck));
    gs_hHwVertexShader = gs_bHwCheck ? fn_hCreateShader(gs_a_ulHwElementCheckShader, sizeof(gs_a_ulHwElementCheckShader))
                                     : fn_hCreateShader(gs_a_ulHwElementShader, sizeof(gs_a_ulHwElementShader));
    if ( gs_hVertexShader == VK_NULL_HANDLE || gs_hFragmentShader == VK_NULL_HANDLE || gs_hHwVertexShader == VK_NULL_HANDLE )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: shader modules failed");
        return 0;
    }

    memset(&stBinding, 0, sizeof(stBinding));
    stBinding.binding = 0;
    stBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    stBinding.descriptorCount = 1;
    stBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    memset(&stSetLayout, 0, sizeof(stSetLayout));
    stSetLayout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    stSetLayout.bindingCount = 1;
    stSetLayout.pBindings = &stBinding;
    M_VK(CreateDescriptorSetLayout)(GLI_g_hVKDevice, &stSetLayout, NULL, &gs_hSetLayout);
    /* set 1: the resident elements' per-draw data (matrices, the CPU's colours per point) and
       the lighting check's counts */
    memset(a_stHwBinding, 0, sizeof(a_stHwBinding));
    a_stHwBinding[0].binding = 0;
    a_stHwBinding[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
    a_stHwBinding[0].descriptorCount = 1;
    a_stHwBinding[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    a_stHwBinding[1] = a_stHwBinding[0];
    a_stHwBinding[1].binding = 1;
    a_stHwBinding[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    stSetLayout.bindingCount = 2;
    stSetLayout.pBindings = a_stHwBinding;
    M_VK(CreateDescriptorSetLayout)(GLI_g_hVKDevice, &stSetLayout, NULL, &gs_hHwSetLayout);
    a_hSetLayout[0] = gs_hSetLayout;
    a_hSetLayout[1] = gs_hHwSetLayout;

    /* a set per texture and sampler used (0x400 texture slots of the engine, the white and
       the bitmap textures; a sampler per address mode and anisotropy) */
    stPoolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    stPoolSize.descriptorCount = (0x400 + 2) * C_lVKNbSamplers;
    memset(&stPool, 0, sizeof(stPool));
    stPool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    stPool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    stPool.maxSets = stPoolSize.descriptorCount;
    stPool.poolSizeCount = 1;
    stPool.pPoolSizes = &stPoolSize;
    M_VK(CreateDescriptorPool)(GLI_g_hVKDevice, &stPool, NULL, &gs_hDescriptorPool);

    stPush.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    stPush.offset = 0;
    stPush.size = sizeof(GLI_tdstVKPush);
    memset(&stLayout, 0, sizeof(stLayout));
    stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    stLayout.setLayoutCount = 2;
    stLayout.pSetLayouts = a_hSetLayout;
    stLayout.pushConstantRangeCount = 1;
    stLayout.pPushConstantRanges = &stPush;
    M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &gs_hPipelineLayout);

    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = VK_FILTER_LINEAR;
    stSampler.minFilter = VK_FILTER_LINEAR;
    stSampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    stSampler.maxLod = VK_LOD_CLAMP_NONE;
    for ( i = 0 ; i < C_lVKNbSamplers ; i++ )
    {
        long lAddressMode = i % C_lVKNbAddressModes, lAnisotropy = i / C_lVKNbAddressModes;

        stSampler.addressModeU = (lAddressMode & 2) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
        stSampler.addressModeV = (lAddressMode & 1) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
        /* anisotropies the device lacks: the highest it has */
        if ( lAnisotropy >= GLI_g_lVKNbAnisotropies )
        {
            lAnisotropy = GLI_g_lVKNbAnisotropies - 1;
        }
        stSampler.anisotropyEnable = (lAnisotropy > 0) ? VK_TRUE : VK_FALSE;
        stSampler.maxAnisotropy = (float)(1 << lAnisotropy);
        M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &gs_a_hSampler[i]);
    }
    gs_lAnisotropy = 0;

    memset(&stCommandPool, 0, sizeof(stCommandPool));
    stCommandPool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    stCommandPool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    stCommandPool.queueFamilyIndex = (uint32_t)GLI_g_ulVKQueueFamily;
    M_VK(CreateCommandPool)(GLI_g_hVKDevice, &stCommandPool, NULL, &gs_hCommandPool);
    memset(&stFence, 0, sizeof(stFence));
    stFence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    stFence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    memset(&stSemaphore, 0, sizeof(stSemaphore));
    stSemaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    memset(gs_a_stFrame, 0, sizeof(gs_a_stFrame));
    for ( i = 0 ; i < C_lNbFrames ; i++ )
    {
        memset(&stCommands, 0, sizeof(stCommands));
        stCommands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        stCommands.commandPool = gs_hCommandPool;
        stCommands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        stCommands.commandBufferCount = 1;
        M_VK(AllocateCommandBuffers)(GLI_g_hVKDevice, &stCommands, &gs_a_stFrame[i].hCommands);
        M_VK(CreateFence)(GLI_g_hVKDevice, &stFence, NULL, &gs_a_stFrame[i].hFence);
        M_VK(CreateSemaphore)(GLI_g_hVKDevice, &stSemaphore, NULL, &gs_a_stFrame[i].hAcquired);
    }
    fn_vCreateHwData();
    gs_lFrame = 0;
    gs_bFrameOpen = 0;
    gs_bRendering = 0;
    gs_lNbPipelines = 0;
    gs_stBound.bValid = 0;
    gs_stDraw.bOpen = 0;

    /* the white texture (a draw without texture binds it: the shader does not read it) */
    memset(&gs_stWhite, 0, sizeof(gs_stWhite));
    memset(&gs_stBitmap, 0, sizeof(gs_stBitmap));
    gs_bBitmapReady = 0;
    if ( !GLI_fn_bCreateTextureImage(&gs_stWhite, 1, 1, 1) || !GLI_fn_bBeginTextureUpload(&gs_stWhite, 1) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: textures cannot be made");
        return 0;
    }
    p_vTexels = GLI_fn_p_vTextureUploadLevel(&gs_stWhite, 0, 1, 1);
    if ( p_vTexels != NULL )
    {
        memcpy(p_vTexels, &ulWhite, 4);
    }
    GLI_fn_vEndTextureUpload(&gs_stWhite, 1);
    GLI_fn_vFlushTextureUploads();
    GLI_fn_hGetTextureSet(&gs_stWhite, 0);

    GLI_VK_fn_vResetRenderStates();
    return 1;
}

static void fn_vDestroySwapchainImages(void)
{
    uint32_t i;

    for ( i = 0 ; i < gs_ulNbImages ; i++ )
    {
        M_VK(DestroySemaphore)(GLI_g_hVKDevice, gs_a_hRendered[i], NULL);
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_a_hImageView[i], NULL);
        gs_a_hImageView[i] = VK_NULL_HANDLE;
    }
    gs_ulNbImages = 0;
    fn_vDestroyTarget();
}

void __cdecl GLI_VK_fn_vCloseRenderer(void)
{
    long i, j;

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return;
    }
    M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
    gs_bFrameOpen = 0;
    gs_bRendering = 0;
    gs_stDraw.bOpen = 0;
    GLI_g_bVKWithheld = 0;
    if ( GLI_g_p_fn_vVKModernClose != NULL )
    {
        GLI_g_p_fn_vVKModernClose();
    }
    if ( gs_p_stFrameTimes != NULL )
    {
        fflush(gs_p_stFrameTimes);      /* stays open: the device may be made again */
    }
    fn_vDestroySwapchainImages();
    if ( gs_hSwapchain != VK_NULL_HANDLE )
    {
        M_VK(DestroySwapchainKHR)(GLI_g_hVKDevice, gs_hSwapchain, NULL);
        gs_hSwapchain = VK_NULL_HANDLE;
    }
    GLI_fn_vDestroyTextureImage(&gs_stBitmap);
    GLI_fn_vDestroyTextureImage(&gs_stWhite);
    gs_bBitmapReady = 0;
    fn_vDestroyPipelines();
    for ( i = 0 ; i < C_lNbFrames ; i++ )
    {
        for ( j = 0 ; j < C_lNbChunks ; j++ )
        {
            if ( gs_a_stFrame[i].a_stChunk[j].hBuffer != VK_NULL_HANDLE )
            {
                M_VK(DestroyBuffer)(GLI_g_hVKDevice, gs_a_stFrame[i].a_stChunk[j].hBuffer, NULL);
                M_VK(FreeMemory)(GLI_g_hVKDevice, gs_a_stFrame[i].a_stChunk[j].hMemory, NULL);
            }
        }
        if ( gs_a_stFrame[i].hHwBuffer != VK_NULL_HANDLE )
        {
            M_VK(DestroyBuffer)(GLI_g_hVKDevice, gs_a_stFrame[i].hHwBuffer, NULL);
            M_VK(FreeMemory)(GLI_g_hVKDevice, gs_a_stFrame[i].hHwMemory, NULL);
        }
        if ( gs_a_stFrame[i].hTimes != VK_NULL_HANDLE )
        {
            M_VK(DestroyQueryPool)(GLI_g_hVKDevice, gs_a_stFrame[i].hTimes, NULL);
        }
        M_VK(DestroyFence)(GLI_g_hVKDevice, gs_a_stFrame[i].hFence, NULL);
        M_VK(DestroySemaphore)(GLI_g_hVKDevice, gs_a_stFrame[i].hAcquired, NULL);
    }
    memset(gs_a_stFrame, 0, sizeof(gs_a_stFrame));
    M_VK(DestroyCommandPool)(GLI_g_hVKDevice, gs_hCommandPool, NULL);
    for ( i = 0 ; i < C_lVKNbSamplers ; i++ )
    {
        M_VK(DestroySampler)(GLI_g_hVKDevice, gs_a_hSampler[i], NULL);
        gs_a_hSampler[i] = VK_NULL_HANDLE;
    }
    M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, gs_hPipelineLayout, NULL);
    M_VK(DestroyDescriptorPool)(GLI_g_hVKDevice, gs_hDescriptorPool, NULL);
    M_VK(DestroyDescriptorSetLayout)(GLI_g_hVKDevice, gs_hSetLayout, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hVertexShader, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hFragmentShader, NULL);
    if ( gs_hHwDescriptorPool != VK_NULL_HANDLE )
        M_VK(DestroyDescriptorPool)(GLI_g_hVKDevice, gs_hHwDescriptorPool, NULL);
    M_VK(DestroyDescriptorSetLayout)(GLI_g_hVKDevice, gs_hHwSetLayout, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwVertexShader, NULL);
    gs_hHwDescriptorPool = VK_NULL_HANDLE;
    gs_hHwSetLayout = VK_NULL_HANDLE;
    gs_hHwVertexShader = VK_NULL_HANDLE;
    gs_hCommandPool = VK_NULL_HANDLE;
    gs_hPipelineLayout = VK_NULL_HANDLE;
    gs_hDescriptorPool = VK_NULL_HANDLE;
    gs_hSetLayout = VK_NULL_HANDLE;
    gs_hVertexShader = VK_NULL_HANDLE;
    gs_hFragmentShader = VK_NULL_HANDLE;
    gs_p_stTexture = NULL;
}

/*
 ----------------------------------------------------------------------------------------
  Description : the frame: rendering opened and closed around copies, the work recorded
                so far sent, the present
 ----------------------------------------------------------------------------------------
 */
/* the draw being extended, recorded */
static void fn_vCloseDraw(void)
{
    if ( gs_stDraw.bOpen )
    {
        M_VK(CmdDraw)(gs_a_stFrame[gs_lFrame].hCommands, gs_stDraw.ulCount, 1, gs_stDraw.ulFirst, 0);
#if defined(USE_PROFILER)
        gs_lNbDraws++;
        gs_lNbVertices += (long)gs_stDraw.ulCount;
#endif /* USE_PROFILER */
        gs_stDraw.bOpen = 0;
    }
}

/* the driver's viewport */
static void fn_vGetTargetViewport(VkViewport *p_stViewport)
{
    /* the shaders move the vertices by the Direct3D 6 driver's half pixel in
       the window's pixels (pixel centres on whole coordinates); at another render scale the
       target's pixels take half a target pixel instead, so its first column and row are
       covered as at the window's size (nothing moves at 1x) */
    p_stViewport->x = 0.5f - 0.5f * (float)gs_stRenderExtent.width / (float)gs_stExtent.width;
    p_stViewport->y = 0.5f - 0.5f * (float)gs_stRenderExtent.height / (float)gs_stExtent.height;
    p_stViewport->width = (float)gs_stRenderExtent.width;
    p_stViewport->height = (float)gs_stRenderExtent.height;
    p_stViewport->minDepth = 0.0f;
    p_stViewport->maxDepth = 1.0f;
}

/* the driver's viewport, and the whole target as the clip window */
static void fn_vSetTargetViewport(VkCommandBuffer hCommands)
{
    VkViewport stViewport;
    VkRect2D stScissor;

    fn_vGetTargetViewport(&stViewport);
    stScissor.offset.x = 0;
    stScissor.offset.y = 0;
    stScissor.extent = gs_stRenderExtent;
    M_VK(CmdSetViewport)(hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
    gs_bScissorClipped = 0;
}

/* FIX(BUGS.md#58) a rendering that goes on with the target after another one wrote it */
static void fn_vContinueBarrier(VkCommandBuffer hCommands)
{
    VkMemoryBarrier2 stMemory;
    VkDependencyInfo stDependency;

    memset(&stMemory, 0, sizeof(stMemory));
    stMemory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    stMemory.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    stMemory.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    stMemory.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT
                            | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    stMemory.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
                             | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    memset(&stDependency, 0, sizeof(stDependency));
    stDependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    stDependency.memoryBarrierCount = 1;
    stDependency.pMemoryBarriers = &stMemory;
    M_VK(CmdPipelineBarrier2)(hCommands, &stDependency);
}

static void fn_vDrawKeptBars(void);

static void fn_vOpenRendering(void)
{
    VkCommandBuffer hCommands = gs_a_stFrame[gs_lFrame].hCommands;
    VkRenderingAttachmentInfo stColor, stDepth;
    VkRenderingInfo stInfo;

    if ( gs_bRendering )
    {
        return;
    }
    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = gs_hTargetView;
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = (gs_lClearWaiting & C_lClearColor) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memcpy(stColor.clearValue.color.float32, gs_a4_xClearColor, sizeof(gs_a4_xClearColor));
    if ( gs_hMultiView != VK_NULL_HANDLE )
    {
        /* kept (the rendering may go on after an upload), resolved at each end */
        stColor.imageView = gs_hMultiView;
        stColor.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        stColor.resolveImageView = gs_hTargetView;
        stColor.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stDepth.imageView = gs_hDepthView;
    stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    stDepth.loadOp = (gs_lClearWaiting & C_lClearDepth) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stDepth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    stDepth.clearValue.depthStencil.depth = 0.0f;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = gs_stRenderExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    stInfo.pDepthAttachment = &stDepth;
    if ( gs_lClearWaiting != (C_lClearColor | C_lClearDepth) )
    {
        fn_vContinueBarrier(hCommands);
    }
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    gs_bRendering = 1;
    gs_lClearWaiting = 0;

    fn_vSetTargetViewport(hCommands);
    fn_vDrawKeptBars();
}

static void fn_vEndRendering(void)
{
    fn_vCloseDraw();
    if ( gs_bRendering )
    {
        M_VK(CmdEndRendering)(gs_a_stFrame[gs_lFrame].hCommands);
        gs_bRendering = 0;
    }
}

/* an element's vertex bindings: its own, then a morph's end element's (VK_NULL_HANDLE: its own
   again, which the vertex shaders do not read) */
static void fn_vElementBuffers(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkBuffer hEndBuffer,
                               VkDeviceSize ulEndVertexOffset, VkBuffer *a_hBuffer, VkDeviceSize *a_ulOffset)
{
    a_hBuffer[0] = hBuffer;
    a_ulOffset[0] = ulVertexOffset;
    a_hBuffer[1] = hEndBuffer != VK_NULL_HANDLE ? hEndBuffer : hBuffer;
    a_ulOffset[1] = hEndBuffer != VK_NULL_HANDLE ? ulEndVertexOffset : ulVertexOffset;
}

/* the frame's command buffer sent: waits for the acquired image on its first submission,
   signals the image's semaphore when it goes to the present; the frame's fence */
static void fn_vSubmit(long bPresent)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    VkSemaphoreSubmitInfo stWait, stSignal;
    VkCommandBufferSubmitInfo stCommands;
    VkSubmitInfo2 stInfo;

    /* the elements made since the last submission (vk_hw.c): their copies sent
       before the frame that may draw them */
    GLI_VK_fn_vReportHwElements();
    if ( gs_bHwCheck )
    {
        /* the lighting check's counts to the host */
        VkMemoryBarrier2 stMemory;
        VkDependencyInfo stDependency;

        memset(&stMemory, 0, sizeof(stMemory));
        stMemory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
        stMemory.srcStageMask = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
        stMemory.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
        stMemory.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
        stMemory.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
        memset(&stDependency, 0, sizeof(stDependency));
        stDependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        stDependency.memoryBarrierCount = 1;
        stDependency.pMemoryBarriers = &stMemory;
        M_VK(CmdPipelineBarrier2)(p_stFrame->hCommands, &stDependency);
    }
    if ( p_stFrame->hTimes != VK_NULL_HANDLE )
    {
        M_VK(CmdWriteTimestamp2)(p_stFrame->hCommands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, p_stFrame->hTimes, 1);
    }
    M_VK(EndCommandBuffer)(p_stFrame->hCommands);
    memset(&stWait, 0, sizeof(stWait));
    stWait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    stWait.semaphore = p_stFrame->hAcquired;
    stWait.stageMask = C_ulAcquireStages;       /* the swapchain image is copied (blitted) into or drawn into */
    memset(&stSignal, 0, sizeof(stSignal));
    stSignal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    stSignal.semaphore = gs_a_hRendered[gs_ulImage];
    stSignal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    memset(&stCommands, 0, sizeof(stCommands));
    stCommands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    stCommands.commandBuffer = p_stFrame->hCommands;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    stInfo.waitSemaphoreInfoCount = gs_bAcquireWaited ? 0 : 1;
    stInfo.pWaitSemaphoreInfos = &stWait;
    stInfo.commandBufferInfoCount = 1;
    stInfo.pCommandBufferInfos = &stCommands;
    stInfo.signalSemaphoreInfoCount = bPresent ? 1 : 0;
    stInfo.pSignalSemaphoreInfos = &stSignal;
    if ( M_VK(QueueSubmit2)(GLI_g_hVKQueue, 1, &stInfo, p_stFrame->hFence) == VK_ERROR_DEVICE_LOST )
    {
        static long s_bSaid = 0;

        if ( !s_bSaid )
        {
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: the graphics device is lost, no picture from here on");
        }
        s_bSaid = 1;
    }
    gs_bAcquireWaited = 1;
}

/* The frames' times (R2_VK_FRAMETIMES): the GPU's is the time between a timestamp at the start
   of the frame's commands and one after their last */
static long fn_bFrameTimes(void)
{
    if ( gs_bFrameTimes < 0 )
    {
        const char *szFile = SDL_getenv("R2_VK_FRAMETIMES");

        gs_p_stFrameTimes = szFile != NULL ? fopen(szFile, "w") : NULL;
        gs_bFrameTimes = gs_p_stFrameTimes != NULL;
    }
    return gs_bFrameTimes;
}

static void fn_vStartGpuTime(GLI_tdstVKFrame *p_stFrame)
{
    if ( !fn_bFrameTimes() || !(GLI_g_stVKDeviceProperties.limits.timestampPeriod > 0.0f) )
    {
        return;
    }
    if ( p_stFrame->hTimes == VK_NULL_HANDLE )
    {
        VkQueryPoolCreateInfo stInfo;

        memset(&stInfo, 0, sizeof(stInfo));
        stInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        stInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        stInfo.queryCount = 2;
        if ( M_VK(CreateQueryPool)(GLI_g_hVKDevice, &stInfo, NULL, &p_stFrame->hTimes) != VK_SUCCESS )
        {
            p_stFrame->hTimes = VK_NULL_HANDLE;
            return;
        }
    }
    M_VK(CmdResetQueryPool)(p_stFrame->hCommands, p_stFrame->hTimes, 0, 2);
    M_VK(CmdWriteTimestamp2)(p_stFrame->hCommands, VK_PIPELINE_STAGE_2_NONE, p_stFrame->hTimes, 0);
}

/* the line of the frame drawn last with these commands, done (its fence) */
static void fn_vWriteFrameTimes(GLI_tdstVKFrame *p_stFrame)
{
    uint64_t a_ulTime[4];
    double dGpuTime = 0.0;

    if ( !fn_bFrameTimes() || p_stFrame->dCpuTime <= 0.0 )
    {
        return;
    }
    if ( p_stFrame->hTimes != VK_NULL_HANDLE
         && M_VK(GetQueryPoolResults)(GLI_g_hVKDevice, p_stFrame->hTimes, 0, 2, sizeof(a_ulTime), a_ulTime,
                                      2 * sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT) == VK_SUCCESS
         && a_ulTime[1] != 0 && a_ulTime[3] != 0 )
    {
        dGpuTime = (double)(a_ulTime[2] - a_ulTime[0]) * GLI_g_stVKDeviceProperties.limits.timestampPeriod * 1e-6;
    }
    fprintf(gs_p_stFrameTimes, "%.4f %.4f %.4f %ld %ld\n", p_stFrame->dCpuTime, p_stFrame->dWaitTime, dGpuTime,
            p_stFrame->lNbNewPipelines, p_stFrame->bHandedOver);
    p_stFrame->dCpuTime = 0.0;
    p_stFrame->bHandedOver = 0;
}

/* the frame recorded and sent: its CPU time */
static void fn_vEndCpuTime(GLI_tdstVKFrame *p_stFrame)
{
    double dTick = 1000.0 / (double)SDL_GetPerformanceFrequency();

    if ( fn_bFrameTimes() )
    {
        p_stFrame->dCpuTime = gs_ulFrameStart != 0
                              ? (double)(SDL_GetPerformanceCounter() - gs_ulFrameStart - gs_ulFrameWaited) * dTick : 0.0;
        p_stFrame->dWaitTime = (double)gs_ulFrameWaited * dTick;
        p_stFrame->lNbNewPipelines = gs_lNbPipelines - gs_lFramePipelines;
    }
}

/* the present returned: the next frame starts */
static void fn_vStartCpuTime(void)
{
    if ( fn_bFrameTimes() )
    {
        gs_ulFrameStart = SDL_GetPerformanceCounter();
        gs_ulFrameWaited = 0;
        gs_lFramePipelines = gs_lNbPipelines;
    }
}

/* the command buffer of the frame begun (again), nothing bound */
static void fn_vBeginCommands(void)
{
    VkCommandBufferBeginInfo stBegin;

    M_VK(ResetCommandBuffer)(gs_a_stFrame[gs_lFrame].hCommands, 0);
    memset(&stBegin, 0, sizeof(stBegin));
    stBegin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    stBegin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    M_VK(BeginCommandBuffer)(gs_a_stFrame[gs_lFrame].hCommands, &stBegin);
    fn_vStartGpuTime(&gs_a_stFrame[gs_lFrame]);
    gs_stBound.bValid = 0;
    gs_bStatesChanged = 1;
}

void __cdecl GLI_fn_vFinishRecordedWork(void)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return;
    }
    if ( gs_bFrameOpen )
    {
        fn_vEndRendering();
        fn_vSubmit(0);
        M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence, VK_TRUE, UINT64_MAX);
        M_VK(ResetFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence);
        p_stFrame->lChunk = 0;
        p_stFrame->ulUsed = 0;
        fn_vBeginCommands();
    }
    M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
}

/* an open frame dropped without a present (its image stays with the old swapchain) */
static void fn_vDropFrame(void)
{
    if ( gs_bFrameOpen )
    {
        fn_vEndRendering();
        fn_vSubmit(0);
        gs_bFrameOpen = 0;
        gs_lFrame = (gs_lFrame + 1) % C_lNbFrames;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description : the swapchain at the window's size, its present mode the one the flips
                ask for; the depth buffer at that size. 0 while the window has no size.
 ----------------------------------------------------------------------------------------
 */
/* The render scale the engine asks for, within what the device can blit */
static long fn_lGetRenderScale(void)
{
    long lScale;

    lScale = (long)GLD_PC_lGetQuality(GLD_PC_C_lQualityRenderScale);
    if ( lScale < 50 || gs_lRenderScaleLimit <= 100 )
    {
        return 100;
    }
    return (lScale > gs_lRenderScaleLimit) ? gs_lRenderScaleLimit : lScale;
}

/* The samples the engine asks for, within what the device takes (1, 2, 4, 8) */
static long fn_lGetSamples(void)
{
    long lSamples;

    lSamples = (long)GLD_PC_lGetQuality(GLD_PC_C_lQualityAntiAliasing);
    if ( lSamples > gs_lSamplesLimit )
    {
        lSamples = gs_lSamplesLimit;
    }
    return (lSamples == 2 || lSamples == 4 || lSamples == 8) ? lSamples : 1;
}

/* the barrier from the swapchain image's last use to the next */
static void fn_vUseImage(VkCommandBuffer hCommands, VkImageLayout eLayout, VkPipelineStageFlags2 ulStage, VkAccessFlags2 ulAccess)
{
    GLI_fn_vVKImageBarrier(hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_ASPECT_COLOR_BIT, gs_eImageLayout, eLayout,
                           gs_ulImageStage, gs_ulImageAccess, ulStage, ulAccess);
    gs_eImageLayout = eLayout;
    gs_ulImageStage = ulStage;
    gs_ulImageAccess = ulAccess;
}

static void fn_vDestroyTarget(void)
{
    if ( gs_hMultiView != VK_NULL_HANDLE )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hMultiView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hMultiImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hMultiMemory, NULL);
    }
    gs_hMultiView = VK_NULL_HANDLE;
    gs_hMultiImage = VK_NULL_HANDLE;
    gs_hMultiMemory = VK_NULL_HANDLE;
    if ( gs_hDepthView != VK_NULL_HANDLE )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hDepthView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hDepthImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hDepthMemory, NULL);
    }
    gs_hDepthView = VK_NULL_HANDLE;
    gs_hDepthImage = VK_NULL_HANDLE;
    gs_hDepthMemory = VK_NULL_HANDLE;
    if ( gs_hTargetView != VK_NULL_HANDLE && !gs_bTargetIsImage )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hTargetView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hTargetImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hTargetMemory, NULL);
    }
    gs_hTargetView = VK_NULL_HANDLE;
    gs_hTargetImage = VK_NULL_HANDLE;
    gs_hTargetMemory = VK_NULL_HANDLE;
}

/* the colour target and the depth buffer at lScale % of the swapchain's extent, with lSamples
   samples a pixel (the device idle: they and the pipelines may be in use by the frames in
   flight) */
/* the pipelines the 70 levels need, before anything is drawn: made during play each costs its frame up to 5 ms */
static void fn_vMakePipelines(void)
{
    static const unsigned long a_ulKey[] = {
        0, C_ulKeyBlend | 0x56, C_ulKeyBlend | 0x52,     /* D3DBLEND_SRCALPHA with INVSRCALPHA and with ONE */
        C_ulKeyHw, C_ulKeyHw | C_ulKeyCullBack, C_ulKeyHw | C_ulKeyCullFront };
    long i;

    for ( i = 0 ; i < (long)(sizeof(a_ulKey) / sizeof(a_ulKey[0])) ; i++ )
    {
        fn_hGetPipeline(a_ulKey[i]);
    }
}

static long fn_bCreateTarget(long lScale, long lSamples)
{
    uint32_t ulMax = GLI_g_stVKDeviceProperties.limits.maxImageDimension2D;

    fn_vDestroyTarget();
    if ( lSamples != gs_lSamples )
    {
        fn_vDestroyPipelines();
        gs_lSamples = lSamples;
    }
    gs_lRenderScale = lScale;
    gs_stRenderExtent.width = (uint32_t)(((uint64_t)gs_stExtent.width * (uint32_t)lScale + 50) / 100);
    gs_stRenderExtent.height = (uint32_t)(((uint64_t)gs_stExtent.height * (uint32_t)lScale + 50) / 100);
    if ( gs_stRenderExtent.width < 1 ) gs_stRenderExtent.width = 1;
    if ( gs_stRenderExtent.height < 1 ) gs_stRenderExtent.height = 1;
    if ( gs_stRenderExtent.width > ulMax ) gs_stRenderExtent.width = ulMax;
    if ( gs_stRenderExtent.height > ulMax ) gs_stRenderExtent.height = ulMax;
    gs_bTargetIsImage = gs_bImagesDrawable && gs_stRenderExtent.width == gs_stExtent.width && gs_stRenderExtent.height == gs_stExtent.height;
    if ( !gs_bTargetIsImage
         && !GLI_fn_bCreateVKImage(gs_eColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                   VK_IMAGE_ASPECT_COLOR_BIT, (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, 1,
                                   &gs_hTargetImage, &gs_hTargetMemory, &gs_hTargetView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: colour target %ux%u failed", gs_stRenderExtent.width,
                     gs_stRenderExtent.height);
        return 0;
    }
    if ( !GLI_fn_bCreateVKImage(C_eDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                                (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, lSamples,
                                &gs_hDepthImage, &gs_hDepthMemory, &gs_hDepthView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: depth buffer failed");
        return 0;
    }
    if ( lSamples > 1
         && !GLI_fn_bCreateVKImage(gs_eColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                                   (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, lSamples,
                                   &gs_hMultiImage, &gs_hMultiMemory, &gs_hMultiView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %ld-sample image failed", lSamples);
        return 0;
    }
    fn_vMakePipelines();
    return 1;
}

long __cdecl GLI_fn_bCreateSwapchain(void)
{
    VkSurfaceCapabilitiesKHR stCaps;
    VkSwapchainCreateInfoKHR stInfo;
    VkSemaphoreCreateInfo stSemaphore;
    VkSwapchainKHR hOld = gs_hSwapchain;
    VkExtent2D stExtent;
    uint32_t ulNbImages, i;
    int iW = 0, iH = 0;

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return 0;
    }
    fn_vDropFrame();
    M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
    gs_bSwapchainStale = 0;
    fn_vDestroySwapchainImages();
    if ( M_VK(GetPhysicalDeviceSurfaceCapabilitiesKHR)(GLI_g_hVKPhysicalDevice, GLI_g_hVKSurface, &stCaps) != VK_SUCCESS )
    {
        return 0;
    }
    stExtent = stCaps.currentExtent;
    if ( stExtent.width == 0xffffffffu )
    {
        SDL_GetWindowSizeInPixels((SDL_Window *)GLI_VK_g_p_stSDLWindow, &iW, &iH);
        stExtent.width = (uint32_t)iW;
        stExtent.height = (uint32_t)iH;
        if ( stExtent.width < stCaps.minImageExtent.width ) stExtent.width = stCaps.minImageExtent.width;
        if ( stExtent.width > stCaps.maxImageExtent.width ) stExtent.width = stCaps.maxImageExtent.width;
        if ( stExtent.height < stCaps.minImageExtent.height ) stExtent.height = stCaps.minImageExtent.height;
        if ( stExtent.height > stCaps.maxImageExtent.height ) stExtent.height = stCaps.maxImageExtent.height;
    }
    if ( !(stCaps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: the swapchain images cannot be copied into");
        stExtent.width = 0;
    }
    if ( stExtent.width == 0 || stExtent.height == 0 )
    {
        if ( hOld != VK_NULL_HANDLE )
        {
            M_VK(DestroySwapchainKHR)(GLI_g_hVKDevice, hOld, NULL);
            gs_hSwapchain = VK_NULL_HANDLE;
        }
        return 0;
    }
    /* low latency: the fewest images, so that fewer frames wait in the queue to be shown */
    ulNbImages = gs_bWantedLowLatency ? stCaps.minImageCount : stCaps.minImageCount + 1;
    if ( ulNbImages < 2 )
    {
        ulNbImages = 2;
    }
    if ( stCaps.maxImageCount != 0 && ulNbImages > stCaps.maxImageCount )
    {
        ulNbImages = stCaps.maxImageCount;
    }

    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    stInfo.surface = GLI_g_hVKSurface;
    stInfo.minImageCount = ulNbImages;
    stInfo.imageFormat = gs_eColorFormat;
    stInfo.imageColorSpace = gs_eColorSpace;
    stInfo.imageExtent = stExtent;
    stInfo.imageArrayLayers = 1;
    stInfo.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    gs_bImagesDrawable = (stCaps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) != 0;
    if ( gs_bImagesDrawable )
    {
        stInfo.imageUsage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    stInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    stInfo.preTransform = stCaps.currentTransform;
    stInfo.compositeAlpha = (stCaps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
                            ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    stInfo.presentMode = gs_eWantedPresentMode;
    stInfo.clipped = VK_TRUE;
    stInfo.oldSwapchain = hOld;
    if ( M_VK(CreateSwapchainKHR)(GLI_g_hVKDevice, &stInfo, NULL, &gs_hSwapchain) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: swapchain %ux%u failed", stExtent.width, stExtent.height);
        gs_hSwapchain = VK_NULL_HANDLE;
    }
    if ( hOld != VK_NULL_HANDLE )
    {
        M_VK(DestroySwapchainKHR)(GLI_g_hVKDevice, hOld, NULL);
    }
    if ( gs_hSwapchain == VK_NULL_HANDLE )
    {
        return 0;
    }
    gs_ePresentMode = gs_eWantedPresentMode;
    gs_bLowLatency = gs_bWantedLowLatency;
    gs_stExtent = stExtent;

    gs_ulNbImages = C_lNbSwapImages;
    M_VK(GetSwapchainImagesKHR)(GLI_g_hVKDevice, gs_hSwapchain, &gs_ulNbImages, gs_a_hImage);
    memset(&stSemaphore, 0, sizeof(stSemaphore));
    stSemaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for ( i = 0 ; i < gs_ulNbImages ; i++ )
    {
        M_VK(CreateSemaphore)(GLI_g_hVKDevice, &stSemaphore, NULL, &gs_a_hRendered[i]);
        if ( gs_bImagesDrawable )
        {
            VkImageViewCreateInfo stView;

            memset(&stView, 0, sizeof(stView));
            stView.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            stView.image = gs_a_hImage[i];
            stView.viewType = VK_IMAGE_VIEW_TYPE_2D;
            stView.format = gs_eColorFormat;
            stView.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            stView.subresourceRange.levelCount = 1;
            stView.subresourceRange.layerCount = 1;
            if ( M_VK(CreateImageView)(GLI_g_hVKDevice, &stView, NULL, &gs_a_hImageView[i]) != VK_SUCCESS )
            {
                gs_a_hImageView[i] = VK_NULL_HANDLE;
                gs_bImagesDrawable = 0;
            }
        }
    }
    return fn_bCreateTarget(fn_lGetRenderScale(), fn_lGetSamples());
}

/* the frame opened on its swapchain image: colour black, depth 0, nothing bound */
/* The samplers' anisotropy from the engine's setting, taken at a frame's start: the
   first of the frame's samplers in gs_a_hSampler (0: the original's filter) */
static long fn_lGetAnisotropy(void)
{
    long lRatio, lAnisotropy = 0;

    lRatio = (long)GLD_PC_lGetQuality(GLD_PC_C_lQualityAnisotropy);
    while ( lAnisotropy + 1 < GLI_g_lVKNbAnisotropies && (2L << lAnisotropy) <= lRatio )
    {
        lAnisotropy++;
    }
    return lAnisotropy * C_lVKNbAddressModes;
}

/* the render scale and the samples as the options ask, no frame open */
static void fn_vFollowTargetOptions(void)
{
    if ( gs_hSwapchain != VK_NULL_HANDLE && !gs_bSwapchainStale
         && (fn_lGetRenderScale() != gs_lRenderScale || fn_lGetSamples() != gs_lSamples) )
    {
        M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
        if ( !fn_bCreateTarget(fn_lGetRenderScale(), fn_lGetSamples()) )
        {
            gs_bSwapchainStale = 1;
        }
    }
}

static long fn_bBeginFrame(void)
{
    GLI_tdstVKFrame *p_stFrame;
    VkResult eResult;
    long lTry;
    Uint64 ulWait;

    if ( gs_bFrameOpen )
    {
        return 1;
    }
    if ( GLI_g_hVKDevice == VK_NULL_HANDLE || gs_hPipelineLayout == VK_NULL_HANDLE )
    {
        return 0;
    }
    p_stFrame = &gs_a_stFrame[gs_lFrame];
    fn_vFollowTargetOptions();
    for ( lTry = 0 ; lTry < 2 ; lTry++ )
    {
        if ( gs_hSwapchain == VK_NULL_HANDLE || gs_bSwapchainStale )
        {
            if ( !GLI_fn_bCreateSwapchain() )
            {
                return 0;
            }
        }
        ulWait = SDL_GetPerformanceCounter();
        M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence, VK_TRUE, UINT64_MAX);
        eResult = M_VK(AcquireNextImageKHR)(GLI_g_hVKDevice, gs_hSwapchain, UINT64_MAX, p_stFrame->hAcquired,
                                            VK_NULL_HANDLE, &gs_ulImage);
        gs_ulFrameWaited += SDL_GetPerformanceCounter() - ulWait;
        if ( eResult == VK_SUCCESS || eResult == VK_SUBOPTIMAL_KHR )
        {
            if ( eResult == VK_SUBOPTIMAL_KHR )
            {
                gs_bSwapchainStale = 1;     /* made again after this frame */
            }
            break;
        }
        if ( eResult != VK_ERROR_OUT_OF_DATE_KHR )
        {
            return 0;
        }
        gs_bSwapchainStale = 1;
    }
    if ( lTry == 2 )
    {
        return 0;
    }
    M_VK(ResetFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence);
    p_stFrame->lChunk = 0;
    p_stFrame->ulUsed = 0;
    fn_vWriteFrameTimes(p_stFrame);
    if ( gs_bHwCheck && p_stFrame->p_ucHwData != NULL )
    {
        /* the frame's counts, done (its fence) and made visible (fn_vSubmit) */
        uint32_t *p_ulCount = (uint32_t *)p_stFrame->p_ucHwData;

        gs_a_ulHwCheck[0] += p_ulCount[0];
        gs_a_ulHwCheck[1] += p_ulCount[1];
        if ( p_ulCount[2] > gs_a_ulHwCheck[2] )
        {
            gs_a_ulHwCheck[2] = p_ulCount[2];
        }
        gs_a_ulHwCheck[3] += p_ulCount[3];
        gs_a_ulHwCheck[4] += p_ulCount[4];
        gs_a_ulHwCheck[5] += p_ulCount[5];
        if ( p_ulCount[6] > gs_a_ulHwCheck[6] )
        {
            gs_a_ulHwCheck[6] = p_ulCount[6];
        }
        memset(p_ulCount, 0, 7 * sizeof(uint32_t));
    }
    p_stFrame->ulHwUsed = C_ulHwCheckBytes;
    gs_lAnisotropy = fn_lGetAnisotropy();
    gs_bFrameOpen = 1;
    gs_bAcquireWaited = 0;
    fn_vBeginCommands();
    /* after the wait for the acquired image (fn_vSubmit) */
    gs_eImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    gs_ulImageStage = C_ulAcquireStages;
    gs_ulImageAccess = 0;
    if ( gs_bTargetIsImage )
    {
        gs_hTargetImage = gs_a_hImage[gs_ulImage];
        gs_hTargetView = gs_a_hImageView[gs_ulImage];
        fn_vUseImage(p_stFrame->hCommands, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    else
    {
        /* the target's last frame copied out (the copy is in the previous frame's submission) */
        GLI_fn_vVKImageBarrier(p_stFrame->hCommands, gs_hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                               VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    if ( gs_hMultiImage != VK_NULL_HANDLE )
    {
        /* the multisampled image's last frame drawn */
        GLI_fn_vVKImageBarrier(p_stFrame->hCommands, gs_hMultiImage, VK_IMAGE_ASPECT_COLOR_BIT,
                               VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    GLI_fn_vVKImageBarrier(p_stFrame->hCommands, gs_hDepthImage, VK_IMAGE_ASPECT_DEPTH_BIT,
                           VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                           VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                           VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    gs_lClearWaiting = C_lClearColor | C_lClearDepth;
    gs_a4_xClearColor[0] = gs_a4_xClearColor[1] = gs_a4_xClearColor[2] = 0.0f;
    gs_a4_xClearColor[3] = 1.0f;
    gs_stBars.ulCount = 0;
    return 1;
}

/* the present mode of a flip: 1 vertical blank (FIFO), -1 adaptive (FIFO relaxed), 0 none
   (immediate, else mailbox); FIFO where the device has no other */
static VkPresentModeKHR fn_eWantedPresentMode(int iInterval)
{
    VkPresentModeKHR a_eMode[16];
    uint32_t ulNbModes = 16, i;
    long bRelaxed = 0, bImmediate = 0, bMailbox = 0;

    if ( iInterval == 1 )
    {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    if ( M_VK(GetPhysicalDeviceSurfacePresentModesKHR)(GLI_g_hVKPhysicalDevice, GLI_g_hVKSurface, &ulNbModes,
                                                      a_eMode) < 0 )
    {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    for ( i = 0 ; i < ulNbModes ; i++ )
    {
        bRelaxed |= a_eMode[i] == VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        bImmediate |= a_eMode[i] == VK_PRESENT_MODE_IMMEDIATE_KHR;
        bMailbox |= a_eMode[i] == VK_PRESENT_MODE_MAILBOX_KHR;
    }
    if ( iInterval < 0 )
    {
        return bRelaxed ? VK_PRESENT_MODE_FIFO_RELAXED_KHR : VK_PRESENT_MODE_FIFO_KHR;
    }
    return bImmediate ? VK_PRESENT_MODE_IMMEDIATE_KHR : bMailbox ? VK_PRESENT_MODE_MAILBOX_KHR
                                                                 : VK_PRESENT_MODE_FIFO_KHR;
}

/* the frame's picture (the target) into the acquired swapchain image:
   at the same size an exact copy, else a blit with linear filtering */
static void fn_vCopyTarget(VkCommandBuffer hCommands)
{
    VkImageCopy stCopy;
    VkImageBlit stBlit;

    if ( gs_bTargetIsImage )
    {
        return;
    }
    fn_vUseImage(hCommands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    GLI_fn_vVKImageBarrier(hCommands, gs_hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                           VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    if ( gs_stRenderExtent.width != gs_stExtent.width || gs_stRenderExtent.height != gs_stExtent.height )
    {
        memset(&stBlit, 0, sizeof(stBlit));
        stBlit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        stBlit.srcSubresource.layerCount = 1;
        stBlit.dstSubresource = stBlit.srcSubresource;
        stBlit.srcOffsets[1].x = (int32_t)gs_stRenderExtent.width;
        stBlit.srcOffsets[1].y = (int32_t)gs_stRenderExtent.height;
        stBlit.srcOffsets[1].z = 1;
        stBlit.dstOffsets[1].x = (int32_t)gs_stExtent.width;
        stBlit.dstOffsets[1].y = (int32_t)gs_stExtent.height;
        stBlit.dstOffsets[1].z = 1;
        M_VK(CmdBlitImage)(hCommands, gs_hTargetImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           gs_a_hImage[gs_ulImage], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stBlit, VK_FILTER_LINEAR);
        return;
    }
    memset(&stCopy, 0, sizeof(stCopy));
    stCopy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.srcSubresource.layerCount = 1;
    stCopy.dstSubresource = stCopy.srcSubresource;
    stCopy.extent.width = gs_stExtent.width;
    stCopy.extent.height = gs_stExtent.height;
    stCopy.extent.depth = 1;
    M_VK(CmdCopyImage)(hCommands, gs_hTargetImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       gs_a_hImage[gs_ulImage], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stCopy);
}

/* The frame's picture for the regression harness (GLI/Specif/GLI_Drivers.h): recorded behind the
   copy into the swapchain image, handed over once the frame is drawn */
typedef struct tdstPicture_
{
    VkBuffer        hBuffer;        /* VK_NULL_HANDLE: no picture of this frame */
    VkDeviceMemory  hMemory;
    void            *p_vPixels;
} tdstPicture;

static void fn_vRecordPicture(VkCommandBuffer hCommands, tdstPicture *p_stPicture)
{
    VkBufferImageCopy stRegion;

    memset(p_stPicture, 0, sizeof(*p_stPicture));
    if ( GLI_g_p_fn_bPictureWanted == NULL || !GLI_g_p_fn_bPictureWanted()
         || !GLI_fn_bCreateVKBuffer((VkDeviceSize)gs_stExtent.width * gs_stExtent.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                    &p_stPicture->hBuffer, &p_stPicture->hMemory, &p_stPicture->p_vPixels) )
    {
        return;
    }
    fn_vUseImage(hCommands, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    memset(&stRegion, 0, sizeof(stRegion));
    stRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stRegion.imageSubresource.layerCount = 1;
    stRegion.imageExtent.width = gs_stExtent.width;
    stRegion.imageExtent.height = gs_stExtent.height;
    stRegion.imageExtent.depth = 1;
    M_VK(CmdCopyImageToBuffer)(hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               p_stPicture->hBuffer, 1, &stRegion);
}

static void fn_vGivePicture(const GLI_tdstVKFrame *p_stFrame, const tdstPicture *p_stPicture)
{
    unsigned char *p_ucPixels = (unsigned char *)p_stPicture->p_vPixels;
    size_t i, ulSize = (size_t)gs_stExtent.width * gs_stExtent.height * 4;

    if ( p_stPicture->hBuffer == VK_NULL_HANDLE )
    {
        return;
    }
    if ( M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence, VK_TRUE, UINT64_MAX) == VK_SUCCESS )
    {
        for ( i = 0 ; (gs_eColorFormat == VK_FORMAT_R8G8B8A8_UNORM || gs_eColorFormat == VK_FORMAT_R8G8B8A8_SRGB) && i < ulSize ; i += 4 )
        {
            unsigned char ucRed = p_ucPixels[i];

            p_ucPixels[i] = p_ucPixels[i + 2];
            p_ucPixels[i + 2] = ucRed;
        }
        GLI_g_p_fn_vTakePicture(p_ucPixels, (long)gs_stExtent.width * 4, (long)gs_stExtent.width, (long)gs_stExtent.height);
    }
    M_VK(DestroyBuffer)(GLI_g_hVKDevice, p_stPicture->hBuffer, NULL);
    M_VK(FreeMemory)(GLI_g_hVKDevice, p_stPicture->hMemory, NULL);
}

void __cdecl GLI_fn_vPresentFrame(int iInterval, long bLowLatency)
{
    tdstPicture stPicture;
    static int s_iInterval = 2;                 /* the interval last asked (2: none yet) */
    GLI_tdstVKFrame *p_stFrame;
    VkPresentInfoKHR stPresent;
    VkPresentIdKHR stPresentId;
    VkResult eResult;
    long bPresentWait;

    GLI_g_bVKWithheld = 0;
    if ( fn_bFrameTimes() )
    {
        iInterval = 0;
    }
    if ( iInterval != s_iInterval )
    {
        s_iInterval = iInterval;
        gs_eWantedPresentMode = fn_eWantedPresentMode(iInterval);
    }
    gs_bWantedLowLatency = bLowLatency ? 1 : 0;
    if ( (gs_eWantedPresentMode != gs_ePresentMode || gs_bWantedLowLatency != gs_bLowLatency)
         && gs_hSwapchain != VK_NULL_HANDLE )
    {
        gs_bSwapchainStale = 1;
    }
    if ( !fn_bBeginFrame() )
    {
        return;
    }
    p_stFrame = &gs_a_stFrame[gs_lFrame];
    if ( (gs_lClearWaiting & C_lClearColor) || gs_stBars.ulCount != 0 || gs_hMultiView != VK_NULL_HANDLE )
    {
        fn_vOpenRendering();        /* nothing drawn: the clear alone; its end resolves the samples */
    }
    fn_vEndRendering();
    fn_vCopyTarget(p_stFrame->hCommands);
    fn_vRecordPicture(p_stFrame->hCommands, &stPicture);
    fn_vUseImage(p_stFrame->hCommands, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_NONE, 0);
    fn_vSubmit(1);
    fn_vEndCpuTime(p_stFrame);
    fn_vGivePicture(p_stFrame, &stPicture);

    memset(&stPresent, 0, sizeof(stPresent));
    stPresent.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    stPresent.waitSemaphoreCount = 1;
    stPresent.pWaitSemaphores = &gs_a_hRendered[gs_ulImage];
    stPresent.swapchainCount = 1;
    stPresent.pSwapchains = &gs_hSwapchain;
    stPresent.pImageIndices = &gs_ulImage;
    bPresentWait = bLowLatency && GLI_g_stVK.p_fn_WaitForPresentKHR != NULL && !gs_bPresentWaitFailed;
    if ( bPresentWait )
    {
        gs_ulPresentId++;
        memset(&stPresentId, 0, sizeof(stPresentId));
        stPresentId.sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR;
        stPresentId.swapchainCount = 1;
        stPresentId.pPresentIds = &gs_ulPresentId;
        stPresent.pNext = &stPresentId;
    }
    eResult = M_VK(QueuePresentKHR)(GLI_g_hVKQueue, &stPresent);
    if ( eResult == VK_ERROR_OUT_OF_DATE_KHR || eResult == VK_SUBOPTIMAL_KHR )
    {
        gs_bSwapchainStale = 1;
    }
    /* low latency: the next frame (and the input it reads) starts once this one is on the
       screen (present wait, at most 100 ms), else once it is drawn, not one frame ahead */
    if ( bPresentWait && (eResult == VK_SUCCESS || eResult == VK_SUBOPTIMAL_KHR) )
    {
        eResult = GLI_g_stVK.p_fn_WaitForPresentKHR(GLI_g_hVKDevice, gs_hSwapchain, gs_ulPresentId, 100000000);
        if ( eResult != VK_SUCCESS && eResult != VK_TIMEOUT && eResult != VK_SUBOPTIMAL_KHR )
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GliVK: present wait failed (%d), waits for the frame instead",
                        (int)eResult);
            gs_bPresentWaitFailed = eResult != VK_ERROR_OUT_OF_DATE_KHR;
            bPresentWait = 0;
        }
    }
    if ( bLowLatency && !bPresentWait )
    {
        M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence, VK_TRUE, UINT64_MAX);
    }
    gs_bFrameOpen = 0;
    gs_lFrame = (gs_lFrame + 1) % C_lNbFrames;
    fn_vStartCpuTime();

#if defined(USE_PROFILER)
    PRF_fn_vSetIndependantVariableName(0, "VK draws");
    PRF_fn_vSetIndependantVariableName(1, "VK vertices");
    PRF_fn_vSetIndependantVariable(0, gs_lNbDraws);
    PRF_fn_vSetIndependantVariable(1, gs_lNbVertices);
    gs_lNbDraws = 0;
    gs_lNbVertices = 0;
#endif /* USE_PROFILER */
}

/*
 ----------------------------------------------------------------------------------------
  Description : the states a new Direct3D 6 device starts with, then the ones the driver
                sets on it after creating it (GLI_VK_CreateOrResetDevice of that driver)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_VK_fn_vResetRenderStates(void)
{
    memset(gs_a_ulRenderState, 0, sizeof(gs_a_ulRenderState));
    memset(gs_a_ulStageState, 0, sizeof(gs_a_ulStageState));
    gs_a_ulRenderState[GLI_D3DRS_ZWRITEENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_SRCBLEND] = GLI_D3DBLEND_ONE;
    gs_a_ulRenderState[GLI_D3DRS_DESTBLEND] = 1;            /* D3DBLEND_ZERO */
    gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] = GLI_D3DCMP_ALWAYS;

    gs_a_ulRenderState[GLI_D3DRS_ZENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_ZFUNC] = GLI_D3DCMP_GREATEREQUAL;
    gs_a_ulRenderState[GLI_D3DRS_DITHERENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_SPECULARENABLE] = 0;
    gs_a_ulRenderState[GLI_D3DRS_TEXTUREPERSPECTIVE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_CULLMODE] = GLI_D3DCULL_NONE;
    gs_a_ulStageState[GLI_D3DTSS_COLORARG1] = GLI_D3DTA_TEXTURE;
    gs_a_ulStageState[GLI_D3DTSS_COLORARG2] = GLI_D3DTA_DIFFUSE;
    gs_a_ulStageState[GLI_D3DTSS_COLOROP] = GLI_D3DTOP_MODULATE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAARG1] = GLI_D3DTA_TEXTURE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAARG2] = GLI_D3DTA_DIFFUSE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAOP] = 2;              /* D3DTOP_SELECTARG1 */
    gs_a_ulStageState[GLI_D3DTSS_ADDRESSU] = GLI_D3DTADDRESS_WRAP;
    gs_a_ulStageState[GLI_D3DTSS_ADDRESSV] = GLI_D3DTADDRESS_WRAP;
    gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] = 0;
    gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] = GLI_D3DCMP_GREATEREQUAL;
    gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] = 0xc0;
    gs_p_stTexture = NULL;
    gs_bStatesChanged = 1;
}

void __cdecl GLI_VK_fn_vSetViewport(long lScreenWidth, long lScreenHeight)
{
    gs_xScreenWidth = (float)(lScreenWidth > 0 ? lScreenWidth : 1);
    gs_xScreenHeight = (float)(lScreenHeight > 0 ? lScreenHeight : 1);
    gs_bStatesChanged = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : the four device calls of the shared files (GLI_DRV_M_*)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_VK_fn_vSetRenderState(DWORD ulState, DWORD ulValue)
{
    if ( ulState < C_lNbRenderStates )
    {
        if ( gs_a_ulRenderState[ulState] != ulValue )
            gs_bStatesChanged = 1;
        gs_a_ulRenderState[ulState] = ulValue;
    }
}

void __cdecl GLI_VK_fn_vSetTextureStageState(DWORD ulStage, DWORD ulType, DWORD ulValue)
{
    if ( ulStage == 0 && ulType < C_lNbStageStates )
    {
        if ( gs_a_ulStageState[ulType] != ulValue )
            gs_bStatesChanged = 1;
        gs_a_ulStageState[ulType] = ulValue;
    }
}

void __cdecl GLI_VK_fn_vSetTexture(DWORD ulStage, void *p_vTexture)
{
    if ( ulStage == 0 )
    {
        if ( gs_p_stTexture != (GLI_tdstVKTexture *)p_vTexture )
            gs_bStatesChanged = 1;
        gs_p_stTexture = (GLI_tdstVKTexture *)p_vTexture;
    }
}

static VkCompareOp fn_eCompareOp(DWORD ulD3DCmp)
{
    /* D3DCMP_NEVER (1) .. D3DCMP_ALWAYS (8) are VK_COMPARE_OP_NEVER .. _ALWAYS in the same order */
    if ( ulD3DCmp < 1 || ulD3DCmp > 8 )
    {
        return VK_COMPARE_OP_ALWAYS;
    }
    return (VkCompareOp)(VK_COMPARE_OP_NEVER + (ulD3DCmp - 1));
}

/* what a draw binds, each part recorded only when it differs from what is bound */
static void fn_vBind(unsigned long ulPipeline, VkBool32 bDepthTest, VkBool32 bDepthWrite, VkCompareOp eDepthOp,
                     VkDescriptorSet hSet, const GLI_tdstVKPush *p_stPush)
{
    VkCommandBuffer hCommands = gs_a_stFrame[gs_lFrame].hCommands;
    long bValid = gs_stBound.bValid;

    if ( gs_bScissorClipped && !(ulPipeline & C_ulKeyHw) )
    {
        /* the PC branch's vertices come clipped: the whole target */
        VkRect2D stScissor;

        stScissor.offset.x = 0;
        stScissor.offset.y = 0;
        stScissor.extent = gs_stRenderExtent;
        M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
        gs_bScissorClipped = 0;
    }

    if ( !bValid || gs_stBound.ulPipeline != ulPipeline )
    {
        VkPipeline hPipeline = fn_hGetPipeline(ulPipeline);

        if ( hPipeline != VK_NULL_HANDLE )
        {
            M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, hPipeline);
        }
        gs_stBound.ulPipeline = ulPipeline;
    }
    if ( !bValid || gs_stBound.bDepthTest != bDepthTest )
    {
        M_VK(CmdSetDepthTestEnable)(hCommands, bDepthTest);
        gs_stBound.bDepthTest = bDepthTest;
    }
    if ( !bValid || gs_stBound.bDepthWrite != bDepthWrite )
    {
        M_VK(CmdSetDepthWriteEnable)(hCommands, bDepthWrite);
        gs_stBound.bDepthWrite = bDepthWrite;
    }
    if ( !bValid || gs_stBound.eDepthOp != eDepthOp )
    {
        M_VK(CmdSetDepthCompareOp)(hCommands, eDepthOp);
        gs_stBound.eDepthOp = eDepthOp;
    }
    if ( !bValid || gs_stBound.hSet != hSet )
    {
        M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hPipelineLayout, 0, 1, &hSet, 0, NULL);
        gs_stBound.hSet = hSet;
    }
    if ( !bValid || memcmp(&gs_stBound.stPush, p_stPush, sizeof(*p_stPush)) != 0 )
    {
        M_VK(CmdPushConstants)(hCommands, gs_hPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(*p_stPush), p_stPush);
        gs_stBound.stPush = *p_stPush;
    }
    if ( !bValid )
    {
        gs_stBound.hVertexBuffer = VK_NULL_HANDLE;
    }
    gs_stBound.bValid = 1;
}

static void fn_vBindVertexBuffer(VkBuffer hBuffer)
{
    if ( gs_stBound.hVertexBuffer != hBuffer )
    {
        VkDeviceSize ulOffset = 0;

        M_VK(CmdBindVertexBuffers)(gs_a_stFrame[gs_lFrame].hCommands, 0, 1, &hBuffer, &ulOffset);
        gs_stBound.hVertexBuffer = hBuffer;
    }
}

/* the device states bound for a draw of the primitive type (as the OpenGL driver applies them) */
static void fn_vApplyStates(DWORD ulType, unsigned long ulKey)
{
    GLI_tdstVKPush stPush;
    unsigned long ulPipeline = ulKey;
    DWORD ulFog = gs_a_ulRenderState[GLI_D3DRS_FOGCOLOR];
    VkDescriptorSet hSet;

    if ( gs_a_ulRenderState[GLI_D3DRS_ALPHABLENDENABLE] )
    {
        ulPipeline |= C_ulKeyBlend | ((gs_a_ulRenderState[GLI_D3DRS_SRCBLEND] & 0xf) << 4)
                   | (gs_a_ulRenderState[GLI_D3DRS_DESTBLEND] & 0xf);
    }
    if ( ulType == GLI_D3DPT_LINELIST )
    {
        ulPipeline |= C_ulKeyLines;
    }

    memset(&stPush, 0, sizeof(stPush));
    stPush.a_xFogColor[0] = (float)((ulFog >> 16) & 0xff) / 255.0f;
    stPush.a_xFogColor[1] = (float)((ulFog >> 8) & 0xff) / 255.0f;
    stPush.a_xFogColor[2] = (float)(ulFog & 0xff) / 255.0f;
    stPush.a_xFogColor[3] = 1.0f;
    stPush.xScreenWidth = gs_xScreenWidth;
    stPush.xScreenHeight = gs_xScreenHeight;
    stPush.xAlphaRef = (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f;
    stPush.iAlphaTest = gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] != 0 &&
                        gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] == GLI_D3DCMP_GREATEREQUAL;
    stPush.iColorOp = (int)gs_a_ulStageState[GLI_D3DTSS_COLOROP];
    stPush.iAlphaOp = (int)gs_a_ulStageState[GLI_D3DTSS_ALPHAOP];
    stPush.iFog = gs_a_ulRenderState[GLI_D3DRS_FOGENABLE] != 0;
    if ( gs_p_stTexture != NULL )
    {
        long lAddress = ((gs_a_ulStageState[GLI_D3DTSS_ADDRESSU] == GLI_D3DTADDRESS_CLAMP) ? 2 : 0)
                      | ((gs_a_ulStageState[GLI_D3DTSS_ADDRESSV] == GLI_D3DTADDRESS_CLAMP) ? 1 : 0);

        stPush.iHasTexture = 1;
        stPush.iAlphaFormat = gs_p_stTexture->bAlphaFormat != 0;
        stPush.iColorKey = gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE] != 0;
        hSet = GLI_fn_hGetTextureSet(gs_p_stTexture, lAddress);
    }
    else
    {
        hSet = gs_stWhite.a_hSet[0];
    }
    fn_vBind(ulPipeline, gs_a_ulRenderState[GLI_D3DRS_ZENABLE] ? VK_TRUE : VK_FALSE,
             gs_a_ulRenderState[GLI_D3DRS_ZWRITEENABLE] ? VK_TRUE : VK_FALSE,
             fn_eCompareOp(gs_a_ulRenderState[GLI_D3DRS_ZFUNC]), hSet, &stPush);
}

void __cdecl GLI_VK_fn_vDrawPrimitive(DWORD ulType, DWORD ulVertexType, void *p_vVertices, DWORD ulCount, DWORD ulFlags)
{
    VkDeviceSize ulBytes = (VkDeviceSize)ulCount * C_ulVertexSize;
    VkDeviceSize ulOffset;
    VkBuffer hBuffer;
    unsigned char *p_ucData;

    (void)ulVertexType;     /* always D3DFVF_TLVERTEX */
    (void)ulFlags;          /* clip / light flags: the vertices are transformed and lit */

    if ( ulCount == 0 || GLI_g_bVKWithheld || !fn_bBeginFrame() )
    {
        return;
    }
    if ( gs_bKeepingBars && !gs_bRendering && ulType == GLI_D3DPT_TRIANGLELIST && ulCount <= GLI_BLACK_POLYGON_MAX_VERTICES )
    {
        memcpy(gs_stBars.a_stVertex, p_vVertices, (size_t)ulBytes);
        memcpy(gs_stBars.a_ulRenderState, gs_a_ulRenderState, sizeof(gs_a_ulRenderState));
        memcpy(gs_stBars.a_ulStageState, gs_a_ulStageState, sizeof(gs_a_ulStageState));
        gs_stBars.p_stTexture = gs_p_stTexture;
        gs_stBars.ulCount = ulCount;
        return;
    }
    p_ucData = fn_p_ucAllocFrameBytes(ulBytes, &hBuffer, &ulOffset);
    if ( p_ucData == NULL )
    {
        return;
    }
    memcpy(p_ucData, p_vVertices, (size_t)ulBytes);
    /* the same states and type, the vertices right after the draw's: it is extended */
    if ( gs_stDraw.bOpen && !gs_bStatesChanged && gs_stDraw.ulType == ulType
         && gs_stDraw.hBuffer == hBuffer && gs_stDraw.ulEnd == ulOffset )
    {
        gs_stDraw.ulCount += (uint32_t)ulCount;
        gs_stDraw.ulEnd += ulBytes;
        return;
    }
    fn_vCloseDraw();
    fn_vOpenRendering();
    fn_vApplyStates(ulType, 0);
    fn_vBindVertexBuffer(hBuffer);
    gs_stDraw.bOpen = 1;
    gs_stDraw.ulType = ulType;
    gs_stDraw.hBuffer = hBuffer;
    gs_stDraw.ulFirst = (uint32_t)(ulOffset / C_ulVertexSize);
    gs_stDraw.ulCount = (uint32_t)ulCount;
    gs_stDraw.ulEnd = ulOffset + ulBytes;
    gs_bStatesChanged = 0;
}

void __cdecl GLI_VK_fn_vKeepBars(void (*p_fn_vDraw)(void))
{
    gs_bKeepingBars = 1;
    p_fn_vDraw();
    gs_bKeepingBars = 0;
}

static void fn_vDrawKeptBars(void)
{
    DWORD a_ulRenderState[C_lNbRenderStates], a_ulStageState[C_lNbStageStates];
    GLI_tdstVKTexture *p_stTexture = gs_p_stTexture;
    DWORD ulCount = gs_stBars.ulCount;
    long bWithheld = GLI_g_bVKWithheld;

    if ( ulCount == 0 )
    {
        return;
    }
    gs_stBars.ulCount = 0;
    memcpy(a_ulRenderState, gs_a_ulRenderState, sizeof(a_ulRenderState));
    memcpy(a_ulStageState, gs_a_ulStageState, sizeof(a_ulStageState));
    memcpy(gs_a_ulRenderState, gs_stBars.a_ulRenderState, sizeof(a_ulRenderState));
    memcpy(gs_a_ulStageState, gs_stBars.a_ulStageState, sizeof(a_ulStageState));
    gs_p_stTexture = gs_stBars.p_stTexture;
    GLI_g_bVKWithheld = 0;
    gs_bStatesChanged = 1;
    GLI_VK_fn_vDrawPrimitive(GLI_D3DPT_TRIANGLELIST, GLI_D3DFVF_TLVERTEX, gs_stBars.a_stVertex, ulCount, 0);
    fn_vCloseDraw();
    memcpy(gs_a_ulRenderState, a_ulRenderState, sizeof(a_ulRenderState));
    memcpy(gs_a_ulStageState, a_ulStageState, sizeof(a_ulStageState));
    gs_p_stTexture = p_stTexture;
    GLI_g_bVKWithheld = bWithheld;
    gs_bStatesChanged = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : a resident element's draw (vk_hw.c): its per-draw data in the frame's
                buffer, then the element's vertices and indices with the PC branch's states
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vReportHwCheck(void)
{
    if ( !gs_bHwCheck || (gs_a_ulHwCheck[0] == 0 && gs_a_ulHwCheck[3] == 0) )
    {
        return;
    }
    SDL_Log("GliVK: lighting check: %llu points compared, %llu off by more than one level (largest %llu), "
            "%llu with lighting on the CPU; fog: %llu compared, %llu off (largest %llu)", gs_a_ulHwCheck[0],
            gs_a_ulHwCheck[1], gs_a_ulHwCheck[2], gs_a_ulHwCheck[3], gs_a_ulHwCheck[4], gs_a_ulHwCheck[5],
            gs_a_ulHwCheck[6]);
    memset(gs_a_ulHwCheck, 0, sizeof(gs_a_ulHwCheck));
}

unsigned char *__cdecl GLI_fn_p_ucAllocHwData(VkDeviceSize ulBytes, uint32_t *p_ulOffset)
{
    GLI_tdstVKFrame *p_stFrame;
    VkDeviceSize ulAlign = GLI_g_stVKDeviceProperties.limits.minStorageBufferOffsetAlignment;
    VkDeviceSize ulOffset;

    if ( ulBytes > C_ulHwDrawRange || !fn_bBeginFrame() )
    {
        return NULL;
    }
    p_stFrame = &gs_a_stFrame[gs_lFrame];
    if ( p_stFrame->p_ucHwData == NULL || p_stFrame->hHwSet == VK_NULL_HANDLE )
    {
        return NULL;
    }
    if ( ulAlign < 16 )
    {
        ulAlign = 16;
    }
    ulOffset = (p_stFrame->ulHwUsed + ulAlign - 1) / ulAlign * ulAlign;
    if ( ulOffset + C_ulHwDrawRange > C_ulHwDataSize )
    {
        return NULL;
    }
    p_stFrame->ulHwUsed = ulOffset + ulBytes;
    *p_ulOffset = (uint32_t)ulOffset;
    return p_stFrame->p_ucHwData + ulOffset;
}

/* the clip window: the PC branch clips the triangles to its edges, which the vertex shaders
   put at (edge + 0.5) * scale on the target; the pixels drawn of the clipped triangle are those
   whose centre lies on or right of (below) the first edge and left of (above) the second */
static long fn_bGetClipRect(const float *a4_xClipWindow, VkRect2D *p_stRect)
{
    long lLeft, lRight, lTop, lBottom;
    float xScaleX, xScaleY;

    xScaleX = (float)gs_stRenderExtent.width / gs_xScreenWidth;
    xScaleY = (float)gs_stRenderExtent.height / gs_xScreenHeight;
    lLeft = (long)SDL_ceilf((a4_xClipWindow[0] + 0.5f) * xScaleX - 0.5f);
    lRight = (long)SDL_ceilf((a4_xClipWindow[1] + 0.5f) * xScaleX - 0.5f);
    lTop = (long)SDL_ceilf((a4_xClipWindow[2] + 0.5f) * xScaleY - 0.5f);
    lBottom = (long)SDL_ceilf((a4_xClipWindow[3] + 0.5f) * xScaleY - 0.5f);
    if ( lLeft < 0 ) lLeft = 0;
    if ( lTop < 0 ) lTop = 0;
    if ( lRight > (long)gs_stRenderExtent.width ) lRight = (long)gs_stRenderExtent.width;
    if ( lBottom > (long)gs_stRenderExtent.height ) lBottom = (long)gs_stRenderExtent.height;
    if ( lRight <= lLeft || lBottom <= lTop )
    {
        return 0;
    }
    p_stRect->offset.x = (int32_t)lLeft;
    p_stRect->offset.y = (int32_t)lTop;
    p_stRect->extent.width = (uint32_t)(lRight - lLeft);
    p_stRect->extent.height = (uint32_t)(lBottom - lTop);
    return 1;
}

long __cdecl GLI_VK_fn_bDrawHwElement(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkDeviceSize ulIndexOffset,
                                   VkBuffer hEndBuffer, VkDeviceSize ulEndVertexOffset,
                                   uint32_t ulNbIndices, uint32_t ulDataOffset, long lCull, const float *a4_xClipWindow)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    VkCommandBuffer hCommands = p_stFrame->hCommands;
    VkBuffer a_hBuffer[2];
    VkDeviceSize a_ulOffset[2];
    unsigned long ulKey = C_ulKeyHw;
    VkRect2D stScissor;

    if ( !gs_bFrameOpen )
    {
        return 0;
    }
    if ( lCull == GLI_C_lHwCullNegative )
    {
        ulKey |= C_ulKeyCullBack;
    }
    else if ( lCull == GLI_C_lHwCullPositive )
    {
        ulKey |= C_ulKeyCullFront;
    }
    fn_vCloseDraw();
    fn_vOpenRendering();
    fn_vApplyStates(GLI_D3DPT_TRIANGLELIST, ulKey);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hPipelineLayout, 1, 1,
                                &p_stFrame->hHwSet, 1, &ulDataOffset);

    if ( !fn_bGetClipRect(a4_xClipWindow, &stScissor) )
    {
        return 1;
    }
    M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
    gs_bScissorClipped = 1;

    fn_vElementBuffers(hBuffer, ulVertexOffset, hEndBuffer, ulEndVertexOffset, a_hBuffer, a_ulOffset);
    M_VK(CmdBindVertexBuffers)(hCommands, 0, 2, a_hBuffer, a_ulOffset);
    gs_stBound.hVertexBuffer = VK_NULL_HANDLE;
    M_VK(CmdBindIndexBuffer)(hCommands, hBuffer, ulIndexOffset, VK_INDEX_TYPE_UINT16);
    M_VK(CmdDrawIndexed)(hCommands, ulNbIndices, 1, 0, 0, 0);
#if defined(USE_PROFILER)
    gs_lNbDraws++;
    gs_lNbVertices += (long)ulNbIndices;
#endif /* USE_PROFILER */
    return 1;
}

/* the modern renderer (GliModern/) draws the world instead of the engine's draws */
void __cdecl GLI_VK_fn_vWithholdDraws(long bWithhold)
{
    GLI_g_bVKWithheld = bWithhold;
}

/* the frame that comes, before a level's first: 0, not known yet (no swapchain, or a frame is open) */
long __cdecl GLI_VK_fn_bGetTarget(GLI_tdstVKHandOver *p_stFrame)
{
    if ( GLI_g_hVKDevice == VK_NULL_HANDLE || gs_hPipelineLayout == VK_NULL_HANDLE || gs_bFrameOpen )
    {
        return 0;
    }
    fn_vFollowTargetOptions();
    if ( gs_hSwapchain == VK_NULL_HANDLE || gs_bSwapchainStale )
    {
        return 0;
    }
    memset(p_stFrame, 0, sizeof(*p_stFrame));
    p_stFrame->stExtent = gs_stRenderExtent;
    p_stFrame->eColorFormat = gs_eColorFormat;
    p_stFrame->eDepthFormat = C_eDepthFormat;
    p_stFrame->eSamples = (VkSampleCountFlagBits)gs_lSamples;
    p_stFrame->bClear = 1;
    return 1;
}

void __cdecl GLI_VK_fn_vHandOver(const float *a4_xClipWindow, long (*p_fn_bDraw)(const GLI_tdstVKHandOver *p_stFrame))
{
    GLI_tdstVKHandOver stFrame;

    if ( !fn_bBeginFrame() || !fn_bGetClipRect(a4_xClipWindow, &stFrame.stClipWindow) )
    {
        return;
    }
    fn_vEndRendering();
    stFrame.hCommands = gs_a_stFrame[gs_lFrame].hCommands;
    stFrame.stExtent = gs_stRenderExtent;
    stFrame.eColorFormat = gs_eColorFormat;
    stFrame.eDepthFormat = C_eDepthFormat;
    stFrame.eSamples = (VkSampleCountFlagBits)gs_lSamples;
    fn_vGetTargetViewport(&stFrame.stViewport);
    stFrame.xScreenWidth = gs_xScreenWidth;
    stFrame.xScreenHeight = gs_xScreenHeight;
    stFrame.hTargetImage = gs_hTargetImage;
    stFrame.hColorView = gs_hMultiView != VK_NULL_HANDLE ? gs_hMultiView : gs_hTargetView;
    stFrame.lFrame = gs_lFrame;
    stFrame.lFirstSampler = gs_lAnisotropy;
    stFrame.bClear = (gs_lClearWaiting & C_lClearColor) != 0;
    memcpy(stFrame.a4_xClearColor, gs_a4_xClearColor, sizeof(stFrame.a4_xClearColor));
    fn_vContinueBarrier(stFrame.hCommands);
    if ( p_fn_bDraw(&stFrame) )
    {
        gs_lClearWaiting &= ~C_lClearColor;
    }
    gs_a_stFrame[gs_lFrame].bHandedOver = 1;
    gs_stBound.bValid = 0;
    gs_bStatesChanged = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : clear of the whole target (Direct3D 6: viewport Clear2 on the client
                rect). The colour comes as 0x00BBGGRR; Z clears to 0 (GEQUAL test).
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_VK_fn_vClearBuffers(long bZBuffer, long bColor, unsigned long ulColor)
{
    VkClearAttachment a_stClear[2];
    VkClearRect stRect;
    uint32_t ulNbClears = 0;

    if ( (!bZBuffer && !bColor) || !fn_bBeginFrame() )
    {
        return;
    }
    fn_vCloseDraw();
    if ( !gs_bRendering && (!bColor || (gs_lClearWaiting & C_lClearColor)) && (!bZBuffer || (gs_lClearWaiting & C_lClearDepth)) )
    {
        /* with the frame's first draw */
        if ( bColor )
        {
            gs_a4_xClearColor[0] = (float)(ulColor & 0xff) / 255.0f;
            gs_a4_xClearColor[1] = (float)((ulColor >> 8) & 0xff) / 255.0f;
            gs_a4_xClearColor[2] = (float)((ulColor >> 16) & 0xff) / 255.0f;
            gs_stBars.ulCount = 0;
        }
        return;
    }
    fn_vOpenRendering();
    memset(a_stClear, 0, sizeof(a_stClear));
    if ( bColor )
    {
        a_stClear[ulNbClears].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        a_stClear[ulNbClears].clearValue.color.float32[0] = (float)(ulColor & 0xff) / 255.0f;
        a_stClear[ulNbClears].clearValue.color.float32[1] = (float)((ulColor >> 8) & 0xff) / 255.0f;
        a_stClear[ulNbClears].clearValue.color.float32[2] = (float)((ulColor >> 16) & 0xff) / 255.0f;
        a_stClear[ulNbClears].clearValue.color.float32[3] = 1.0f;
        ulNbClears++;
    }
    if ( bZBuffer )
    {
        a_stClear[ulNbClears].aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        a_stClear[ulNbClears].clearValue.depthStencil.depth = 0.0f;
        ulNbClears++;
    }
    memset(&stRect, 0, sizeof(stRect));
    stRect.rect.extent = gs_stRenderExtent;
    stRect.layerCount = 1;
    M_VK(CmdClearAttachments)(gs_a_stFrame[gs_lFrame].hCommands, ulNbClears, a_stClear, 1, &stRect);
}

/* rows of the bitmap texture from the frame's ring (the rest of the texture kept when it
   held a bitmap already) */
static long fn_bCopyBitmapRows(const unsigned int *p_ulRows, long lWidth, long lFirstRow, long lNbRows)
{
    VkCommandBuffer hCommands = gs_a_stFrame[gs_lFrame].hCommands;
    VkDeviceSize ulBytes = (VkDeviceSize)lWidth * (VkDeviceSize)lNbRows * 4;
    VkDeviceSize ulOffset;
    VkBufferImageCopy stCopy;
    VkBuffer hBuffer;
    unsigned char *p_ucData;

    p_ucData = fn_p_ucAllocFrameBytes(ulBytes, &hBuffer, &ulOffset);
    if ( p_ucData == NULL )
    {
        return 0;
    }
    memcpy(p_ucData, p_ulRows, (size_t)ulBytes);
    fn_vEndRendering();
    GLI_fn_vVKImageBarrier(hCommands, gs_stBitmap.hImage, VK_IMAGE_ASPECT_COLOR_BIT,
                           gs_bBitmapReady ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    memset(&stCopy, 0, sizeof(stCopy));
    stCopy.bufferOffset = ulOffset;
    stCopy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stCopy.imageSubresource.layerCount = 1;
    stCopy.imageOffset.y = (int32_t)lFirstRow;
    stCopy.imageExtent.width = (uint32_t)lWidth;
    stCopy.imageExtent.height = (uint32_t)lNbRows;
    stCopy.imageExtent.depth = 1;
    M_VK(CmdCopyBufferToImage)(hCommands, hBuffer, gs_stBitmap.hImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stCopy);
    GLI_fn_vVKImageBarrier(hCommands, gs_stBitmap.hImage, VK_IMAGE_ASPECT_COLOR_BIT,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                           VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gs_bBitmapReady = 1;
    return 1;
}

/* the bitmap texture drawn over the rectangle (inclusive corners) of the screen */
static void fn_vDrawBitmapQuad(long lLeft, long lTop, long lRight, long lBottom)
{
    GLI_tdstTLVertex *p_stQuad;
    GLI_tdstVKPush stPush;
    VkDeviceSize ulOffset;
    VkBuffer hBuffer;
    float xL = (float)lLeft - 0.5f, xT = (float)lTop - 0.5f;
    float xR = (float)lRight + 0.5f, xB = (float)lBottom + 0.5f;
    long i;

    p_stQuad = (GLI_tdstTLVertex *)fn_p_ucAllocFrameBytes(6 * C_ulVertexSize, &hBuffer, &ulOffset);
    if ( p_stQuad == NULL )
    {
        return;
    }
    memset(p_stQuad, 0, 6 * sizeof(GLI_tdstTLVertex));
    for ( i = 0 ; i < 6 ; i++ )
    {
        p_stQuad[i].rhw = 1.0f;
        p_stQuad[i].color = 0xffffffffu;
        p_stQuad[i].specular = 0xff000000u;
    }
    p_stQuad[0].sx = xL; p_stQuad[0].sy = xT; p_stQuad[0].tu = 0.0f; p_stQuad[0].tv = 0.0f;
    p_stQuad[1].sx = xR; p_stQuad[1].sy = xT; p_stQuad[1].tu = 1.0f; p_stQuad[1].tv = 0.0f;
    p_stQuad[2].sx = xR; p_stQuad[2].sy = xB; p_stQuad[2].tu = 1.0f; p_stQuad[2].tv = 1.0f;
    p_stQuad[3] = p_stQuad[0];
    p_stQuad[4] = p_stQuad[2];
    p_stQuad[5].sx = xL; p_stQuad[5].sy = xB; p_stQuad[5].tu = 0.0f; p_stQuad[5].tv = 1.0f;

    memset(&stPush, 0, sizeof(stPush));
    stPush.xScreenWidth = gs_xScreenWidth;
    stPush.xScreenHeight = gs_xScreenHeight;
    stPush.iHasTexture = 1;
    stPush.iColorOp = GLI_D3DTOP_SELECTARG1;
    stPush.iAlphaOp = GLI_D3DTOP_SELECTARG1;
    fn_vCloseDraw();
    fn_vOpenRendering();
    fn_vBind(0, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, GLI_fn_hGetTextureSet(&gs_stBitmap, C_lAddressClampClamp),
             &stPush);
    fn_vBindVertexBuffer(hBuffer);
    M_VK(CmdDraw)(gs_a_stFrame[gs_lFrame].hCommands, 6, 1, (uint32_t)(ulOffset / C_ulVertexSize), 0);
    /* the device states are bound again before the next draw */
    gs_bStatesChanged = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : a 32-bit bitmap (bytes R, G, B, A) drawn over the rectangle (inclusive
                corners) of the screen, outside of the device states (the Direct3D 6
                driver writes such bitmaps into the back buffer directly)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_VK_fn_vDrawBitmap(const unsigned int *p_ulRGBA, long lWidth, long lHeight,
                                long lLeft, long lTop, long lRight, long lBottom)
{
    if ( !fn_bBeginFrame() )
    {
        return;
    }
    if ( gs_stBitmap.hImage == VK_NULL_HANDLE || gs_stBitmap.lWidth != lWidth || gs_stBitmap.lHeight != lHeight )
    {
        /* a texture of the bitmap's size (the old one may still be drawn from) */
        GLI_fn_vFinishRecordedWork();
        GLI_fn_vDestroyTextureImage(&gs_stBitmap);
        gs_bBitmapReady = 0;
        if ( !GLI_fn_bCreateTextureImage(&gs_stBitmap, lWidth, lHeight, 1) )
        {
            return;
        }
    }
    if ( fn_bCopyBitmapRows(p_ulRGBA, lWidth, 0, lHeight) )
    {
        fn_vDrawBitmapQuad(lLeft, lTop, lRight, lBottom);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description : the bitmap last drawn by GLI_VK_fn_vDrawBitmap drawn again with the rows
                lFirstRow to lFirstRow + lNbRows - 1 replaced (p_ulRows: those rows, as
                GLI_VK_fn_vDrawBitmap takes them; no row: the same bitmap). Returns 0 and
                draws nothing when the bitmap texture does not hold a bitmap of that size:
                then the whole bitmap goes through GLI_VK_fn_vDrawBitmap.
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_VK_fn_bDrawBitmapRows(const unsigned int *p_ulRows, long lWidth, long lHeight,
                                    long lFirstRow, long lNbRows,
                                    long lLeft, long lTop, long lRight, long lBottom)
{
    if ( !gs_bBitmapReady || gs_stBitmap.lWidth != lWidth || gs_stBitmap.lHeight != lHeight || !fn_bBeginFrame() )
    {
        return 0;
    }
    if ( lNbRows > 0 && !fn_bCopyBitmapRows(p_ulRows, lWidth, lFirstRow, lNbRows) )
    {
        return 0;
    }
    fn_vDrawBitmapQuad(lLeft, lTop, lRight, lBottom);
    return 1;
}
