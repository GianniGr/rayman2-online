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
  end of each rendering. With the tone map the target (and the multisampled image) is a
  floating-point one, which keeps what additive blending adds above white; at the flip a
  tone map pass (GLI_ToneMap.frag) draws it into an image of the window's format, which is
  then copied or blitted as the target is without it. A list under the same states and primitive type as the one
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
#define C_ulHwStopsOffset   256u        /* the shadow rays' counts per object and light (rays, stopped; vk_hw.c's pairs) */
#define C_ulHwCheckBytes    (C_ulHwStopsOffset + 8u * 0x10000u) /* the lighting check's counts and the shadow rays', at the start of the data */
#define C_ulHwShadowViewBytes 512u      /* after them: the shadow map's view (GLI_tdstVKShadowView), */
#define C_ulHwPointShadowOffset (C_ulHwCheckBytes + 256u)   /* then the moving lights' cubes' (4 floats each) */
#define C_eShadowMapFormat  VK_FORMAT_D32_SFLOAT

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
    VkCommandBuffer hShadowCommands;    /* the shadow map's casters, submitted before hCommands */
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
    VkQueryPool     hTimes;             /* its commands' start and end (R2_VK_GPUTIME) */
#if defined(WIDE_POINTERS)
    VkAccelerationStructureKHR hScene;  /* the top-level structure its set holds (vk_hw.c) */
#endif /* WIDE_POINTERS */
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
/* per-pixel lighting of the resident elements: their vertex shader handing the fragment
   shader what the lighting takes, the fragment shader; the setting read at each frame */
static VkShaderModule        gs_hHwPixelVertexShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hHwFragmentShader = VK_NULL_HANDLE;
static long                  gs_bPixelLighting = 0;
/* ray-traced shadows (V4d2): the fragment shader with ray queries, made where the device has
   them; the setting read at each frame, on while the frame's set holds its scene */
static VkShaderModule        gs_hHwShadowFragmentShader = VK_NULL_HANDLE;
static long                  gs_bShadows = 0;        /* the ray-traced fragment shader: shadows or AO */

/* the drawn actors' shadow map, where the shadows are not ray traced (S1d): the casters
   (GLI_fn_vDrawHwCaster) drawn into a depth image by a command buffer of the frame's own,
   submitted before the frame's draws; the elements' shaders read it (set 1, bindings 3 and 4:
   the image, and the view in the frame's per-draw data, written at the submission) */
typedef struct GLI_tdstVKShadowView_
{
    float   a16_xShadow[16];            /* the view, its centre on whole texels */
    int32_t a4_lCount[4];               /* the map drawn, the squares */
    float   a_a4_xRect[GLI_C_lHwNbShadowRects][4];
} GLI_tdstVKShadowView;
static VkShaderModule        gs_hShadowMapShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hHwMapVertexShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hHwPixelMapVertexShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hTLMapFragmentShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hHwMapFragmentShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hShadowMapFragmentShader = VK_NULL_HANDLE;  /* cut-out casters */
static VkImage               gs_hShadowMap = VK_NULL_HANDLE;
static VkDeviceMemory        gs_hShadowMapMemory = VK_NULL_HANDLE;
static VkImageView           gs_hShadowMapView = VK_NULL_HANDLE;
static VkSampler             gs_hShadowMapSampler = VK_NULL_HANDLE;
static VkPipelineLayout      gs_hShadowMapLayout = VK_NULL_HANDLE;
static VkPipeline            gs_hShadowMapPipeline = VK_NULL_HANDLE;    /* VK_NULL_HANDLE: no map */
static long                  gs_bShadowMapLaidOut = 0;   /* a map drawn once: the image is shader-readable */
static long                  gs_bShadowMapOpen = 0;      /* the frame's shadow commands recording */
static float                 gs_a16_xShadow[16];         /* the engine's view (all 0: none) */
static GLI_tdstVKShadowView  gs_stShadowView;
static long                  gs_bShadowCommandsOpen = 0; /* the submission's shadow commands recording */

/* the moving lights' shadow cubes, where the shadows are not ray traced and the lighting per
   pixel (as the OpenGL driver's): the element draws near a light (GLI_fn_vDrawHwPointCaster)
   kept, then drawn by the shadow commands at the submission into the faces of a depth cube per
   light (one image, GLI_C_lHwNbPointShadows x 6 layers) they may show in; the per-pixel elements'
   shader reads them compared (set 1, bindings 5 and 6; binding 7 the lights, in the frame's
   per-draw data at C_ulHwPointShadowOffset) */
#define C_lPointShadowSize      256         /* a face's texels across */
#define C_lNbPointCasters       0x400
typedef struct GLI_tdstVKPointCaster_
{
    VkBuffer        hBuffer;
    VkBuffer        hEndBuffer;
    VkDeviceSize    ulVertexOffset;
    VkDeviceSize    ulIndexOffset;
    VkDeviceSize    ulEndVertexOffset;
    uint32_t        ulNbIndices;
    uint32_t        ulDataOffset;
    VkDescriptorSet hSet;               /* a cut-out's texture */
    float           xAlphaRef;
    unsigned char   a_ucFaces[GLI_C_lHwNbPointShadows];    /* per light, the faces it may show in */
} GLI_tdstVKPointCaster;
static VkShaderModule        gs_hPointShadowShader = VK_NULL_HANDLE;
static VkShaderModule        gs_hPointShadowFragmentShader = VK_NULL_HANDLE;
static VkImage               gs_hPointShadowMap = VK_NULL_HANDLE;
static VkDeviceMemory        gs_hPointShadowMemory = VK_NULL_HANDLE;
static VkImageView           gs_a_hPointShadowCube[GLI_C_lHwNbPointShadows];
static VkImageView           gs_a_hPointShadowFace[GLI_C_lHwNbPointShadows * 6];
static VkSampler             gs_hPointShadowSampler = VK_NULL_HANDLE;
static VkPipeline            gs_hPointShadowPipeline = VK_NULL_HANDLE;  /* VK_NULL_HANDLE: no cubes */
static long                  gs_bPointShadowLaidOut = 0;    /* the image shader-readable */
static float                 gs_a_a4_xPointShadow[GLI_C_lHwNbPointShadows][4];
static float                 gs_a_xPointShadowNear[GLI_C_lHwNbPointShadows];
static GLI_tdstVKPointCaster gs_a_stPointCaster[C_lNbPointCasters];
static long                  gs_lNbPointCasters = 0;
#define C_ulKeyHwMap    0x8000ul    /* a resident element's draw that reads the shadow map */
static long                  gs_lHwRays = 0;         /* C_lHwRay* of this frame */
static VkDescriptorSetLayout gs_hHwSetLayout = VK_NULL_HANDLE;      /* their per-draw data */
static VkDescriptorPool      gs_hHwDescriptorPool = VK_NULL_HANDLE;
static long                  gs_bHwCheck = 0;        /* the lighting check (R2_VK_LIGHTCHECK) */
static long                  gs_bHitCheck = 0;       /* the rays' hits find their draw's record (R2_VK_HITCHECK) */
static unsigned long long    gs_a_ulHitCheck[2];     /* hits checked, records found */
static long                  gs_lHitFrames = 0;
static unsigned long long    gs_a_ulHwCheck[7];      /* compared, differing, largest difference, skipped;
                                                       fog: compared, differing, largest difference */
static long                  gs_bScissorClipped = 0;    /* an element draw set the clip window */
/* the GPU time of the frames' commands (R2_VK_GPUTIME): logged every C_lGpuTimeFrames frames */
#define C_lGpuTimeFrames    600
static long                  gs_bGpuTime = -1;      /* -1: not read yet */
static double                gs_dGpuTimeSum = 0.0, gs_dGpuTimeMax = 0.0;
static long                  gs_lGpuTimeFrames = 0;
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
/* anti-aliasing: the multisampled image drawn into, resolved into the target */
#define C_lSamplesMax           8
static long             gs_lSamplesLimit = 1;
static long             gs_lSamples = 1;        /* the count the images and pipelines were made with */
static VkImage          gs_hMultiImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hMultiMemory = VK_NULL_HANDLE;
static VkImageView      gs_hMultiView = VK_NULL_HANDLE;
/* the tone map: the target's format, the image of the window's format it is drawn into */
#define C_eToneMapFormat        VK_FORMAT_R16G16B16A16_SFLOAT
static long             gs_lToneMapLimit = 0;
static long             gs_lToneMap = 0;        /* the target was made with the tone map */
static VkFormat         gs_eTargetFormat = VK_FORMAT_UNDEFINED;
static VkImage          gs_hOutputImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hOutputMemory = VK_NULL_HANDLE;
static VkImageView      gs_hOutputView = VK_NULL_HANDLE;
static VkShaderModule   gs_hToneMapVertexShader = VK_NULL_HANDLE;
static VkShaderModule   gs_hToneMapFragmentShader = VK_NULL_HANDLE;
static VkPipeline       gs_hToneMapPipeline = VK_NULL_HANDLE;
static VkDescriptorSet  gs_hToneMapSet = VK_NULL_HANDLE;
/* the bloom (gs_lToneMap's C_lToneMapBloom): what the frame drew above white (GLI_Bloom.frag)
   drawn into an image of half its size, the image's mips made by blits, all added back blurred
   by the tone map (GLI_ToneMap.frag with GLI_BLOOM: set 0 the target, set 1 the image) */
#define C_lToneMapBloom         2
#define C_lNbBloomLevels        6       /* GLI_ToneMap.glsl's */
static long             gs_lBloomLimit = 0;
static VkImage          gs_hBloomImage = VK_NULL_HANDLE;
static VkDeviceMemory   gs_hBloomMemory = VK_NULL_HANDLE;
static VkImageView      gs_hBloomView = VK_NULL_HANDLE;         /* every mip (read) */
static VkImageView      gs_hBloomTargetView = VK_NULL_HANDLE;   /* the first (drawn into) */
static VkExtent2D       gs_stBloomExtent;
static long             gs_lNbBloomLevels = 0;
static VkShaderModule   gs_hBloomFragmentShader = VK_NULL_HANDLE;
static VkShaderModule   gs_hToneMapBloomFragmentShader = VK_NULL_HANDLE;
static VkPipelineLayout gs_hBloomLayout = VK_NULL_HANDLE;
static VkPipeline       gs_hBloomPipeline = VK_NULL_HANDLE;
static VkPipeline       gs_hToneMapBloomPipeline = VK_NULL_HANDLE;
static VkDescriptorSet  gs_hBloomSet = VK_NULL_HANDLE;

/* the open frame */
static long     gs_bFrameOpen = 0;
static long     gs_bAcquireWaited = 0;  /* a submission of the frame waited for the image */
static long     gs_bRendering = 0;      /* inside vkCmdBeginRendering */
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
static void fn_vImageBarrier(VkCommandBuffer hCommands, VkImage hImage, VkImageAspectFlags ulAspect,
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
static long fn_bCreateImage(VkFormat eFormat, VkImageUsageFlags ulUsage, VkImageAspectFlags ulAspect,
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

long __cdecl GLI_fn_bCreateTextureImage(GLI_tdstVKTexture *p_stTexture, long lWidth, long lHeight, long lLevels)
{
    memset(p_stTexture->a_hSet, 0, sizeof(p_stTexture->a_hSet));
    p_stTexture->lWidth = lWidth;
    p_stTexture->lHeight = lHeight;
    return fn_bCreateImage(VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                           VK_IMAGE_ASPECT_COLOR_BIT, lWidth, lHeight, lLevels, 1,
                           &p_stTexture->hImage, &p_stTexture->hMemory, &p_stTexture->hView);
}

void __cdecl GLI_fn_vDestroyTextureImage(GLI_tdstVKTexture *p_stTexture)
{
    GLI_fn_vFreeTextureSets(p_stTexture);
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
#define C_ulKeyHwPixel  0x2000ul    /* a resident element's draw lit per pixel */
#define C_ulKeyHwShadow 0x4000ul    /* its per-pixel lights shadowed by ray queries */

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
        if ( ulKey & C_ulKeyHwPixel )
        {
            a_stStage[0].module = gs_hHwPixelVertexShader;
            a_stStage[1].module = (ulKey & C_ulKeyHwShadow) ? gs_hHwShadowFragmentShader : gs_hHwFragmentShader;
        }
        if ( ulKey & C_ulKeyHwMap )
        {
            a_stStage[0].module = (ulKey & C_ulKeyHwPixel) ? gs_hHwPixelMapVertexShader : gs_hHwMapVertexShader;
            a_stStage[1].module = (ulKey & C_ulKeyHwPixel) ? gs_hHwMapFragmentShader : gs_hTLMapFragmentShader;
        }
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
    stRendering.pColorAttachmentFormats = &gs_eTargetFormat;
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

/* the tone map pass: one triangle over the picture into the window's format, no depth, no
   blending (set 0 the target); the bloom's passes the same, with their fragment shader, format
   and layout */
static VkPipeline fn_hCreatePassPipeline(VkShaderModule hFragment, const VkFormat *p_eFormat, VkPipelineLayout hLayout)
{
    static const VkDynamicState a_eDynamic[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineShaderStageCreateInfo a_stStage[2];
    VkPipelineVertexInputStateCreateInfo stVertexInput;
    VkPipelineInputAssemblyStateCreateInfo stAssembly;
    VkPipelineViewportStateCreateInfo stViewport;
    VkPipelineRasterizationStateCreateInfo stRaster;
    VkPipelineMultisampleStateCreateInfo stMultisample;
    VkPipelineColorBlendAttachmentState stBlendAttachment;
    VkPipelineColorBlendStateCreateInfo stBlend;
    VkPipelineDynamicStateCreateInfo stDynamic;
    VkPipelineRenderingCreateInfo stRendering;
    VkGraphicsPipelineCreateInfo stInfo;
    VkPipeline hPipeline = VK_NULL_HANDLE;

    memset(a_stStage, 0, sizeof(a_stStage));
    a_stStage[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a_stStage[0].module = gs_hToneMapVertexShader;
    a_stStage[0].pName = "main";
    a_stStage[1] = a_stStage[0];
    a_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a_stStage[1].module = hFragment;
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
    stMultisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    memset(&stBlendAttachment, 0, sizeof(stBlendAttachment));
    stBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT
                                       | VK_COLOR_COMPONENT_A_BIT;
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
    stRendering.pColorAttachmentFormats = p_eFormat;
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
    stInfo.pColorBlendState = &stBlend;
    stInfo.pDynamicState = &stDynamic;
    stInfo.layout = hLayout;
    if ( M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &hPipeline) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: tone map pipeline failed");
        return VK_NULL_HANDLE;
    }
    return hPipeline;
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
/* the moving lights' cubes: one depth image of GLI_C_lHwNbPointShadows x 6 layers, a cube view
   per light (read), a view per face (drawn into), the compared sampler; 0 when one fails */
static void fn_vDestroyShadowMap(void);

static long fn_bCreatePointShadowMap(void)
{
    VkImageCreateInfo stInfo;
    VkImageViewCreateInfo stView;
    VkMemoryRequirements stNeeds;
    VkMemoryAllocateInfo stAlloc;
    VkSamplerCreateInfo stSampler;
    long lType, i;

    if ( gs_hPointShadowShader == VK_NULL_HANDLE || gs_hPointShadowFragmentShader == VK_NULL_HANDLE )
    {
        return 0;
    }
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    stInfo.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    stInfo.imageType = VK_IMAGE_TYPE_2D;
    stInfo.format = C_eShadowMapFormat;
    stInfo.extent.width = (uint32_t)C_lPointShadowSize;
    stInfo.extent.height = (uint32_t)C_lPointShadowSize;
    stInfo.extent.depth = 1;
    stInfo.mipLevels = 1;
    stInfo.arrayLayers = (uint32_t)(GLI_C_lHwNbPointShadows * 6);
    stInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    stInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    stInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    stInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    stInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if ( M_VK(CreateImage)(GLI_g_hVKDevice, &stInfo, NULL, &gs_hPointShadowMap) != VK_SUCCESS )
    {
        gs_hPointShadowMap = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(GetImageMemoryRequirements)(GLI_g_hVKDevice, gs_hPointShadowMap, &stNeeds);
    lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if ( lType < 0 )
    {
        lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits, 0);
    }
    memset(&stAlloc, 0, sizeof(stAlloc));
    stAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    stAlloc.allocationSize = stNeeds.size;
    stAlloc.memoryTypeIndex = (uint32_t)lType;
    if ( lType < 0 || M_VK(AllocateMemory)(GLI_g_hVKDevice, &stAlloc, NULL, &gs_hPointShadowMemory) != VK_SUCCESS )
    {
        gs_hPointShadowMemory = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(BindImageMemory)(GLI_g_hVKDevice, gs_hPointShadowMap, gs_hPointShadowMemory, 0);
    memset(&stView, 0, sizeof(stView));
    stView.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    stView.image = gs_hPointShadowMap;
    stView.format = C_eShadowMapFormat;
    stView.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    stView.subresourceRange.levelCount = 1;
    for ( i = 0 ; i < GLI_C_lHwNbPointShadows ; i++ )
    {
        stView.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
        stView.subresourceRange.baseArrayLayer = (uint32_t)(6 * i);
        stView.subresourceRange.layerCount = 6;
        if ( M_VK(CreateImageView)(GLI_g_hVKDevice, &stView, NULL, &gs_a_hPointShadowCube[i]) != VK_SUCCESS )
        {
            gs_a_hPointShadowCube[i] = VK_NULL_HANDLE;
            return 0;
        }
    }
    for ( i = 0 ; i < GLI_C_lHwNbPointShadows * 6 ; i++ )
    {
        stView.viewType = VK_IMAGE_VIEW_TYPE_2D;
        stView.subresourceRange.baseArrayLayer = (uint32_t)i;
        stView.subresourceRange.layerCount = 1;
        if ( M_VK(CreateImageView)(GLI_g_hVKDevice, &stView, NULL, &gs_a_hPointShadowFace[i]) != VK_SUCCESS )
        {
            gs_a_hPointShadowFace[i] = VK_NULL_HANDLE;
            return 0;
        }
    }
    /* compared and filtered 2 x 2 (as GL's GL_LEQUAL compare with linear filtering) */
    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = VK_FILTER_LINEAR;
    stSampler.minFilter = VK_FILTER_LINEAR;
    stSampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    stSampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.compareEnable = VK_TRUE;
    stSampler.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    if ( M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &gs_hPointShadowSampler) != VK_SUCCESS )
    {
        gs_hPointShadowSampler = VK_NULL_HANDLE;
        return 0;
    }
    return 1;
}

/* the shadow map's image, sampler and depth-only pipeline; none (gs_hShadowMapPipeline
   VK_NULL_HANDLE) when one cannot be made, nor when the moving lights' cubes cannot (their
   bindings are in the same set) */
static void fn_vCreateShadowMap(void)
{
    VkPushConstantRange a_stPush[2];
    VkPipelineLayoutCreateInfo stLayout;
    VkDescriptorSetLayout a_hSetLayout[2];
    VkSamplerCreateInfo stSampler;
    VkPipelineShaderStageCreateInfo a_stStage[2];
    VkVertexInputBindingDescription a_stBinding[2];
    VkVertexInputAttributeDescription a_stAttribute[3];
    VkPipelineVertexInputStateCreateInfo stVertexInput;
    VkPipelineInputAssemblyStateCreateInfo stAssembly;
    VkViewport stViewport;
    VkRect2D stScissor;
    VkPipelineViewportStateCreateInfo stViewportState;
    VkPipelineRasterizationStateCreateInfo stRaster;
    VkPipelineMultisampleStateCreateInfo stMultisample;
    VkPipelineDepthStencilStateCreateInfo stDepth;
    VkPipelineRenderingCreateInfo stRendering;
    VkGraphicsPipelineCreateInfo stInfo;
    VkFormat eFormat = C_eShadowMapFormat;

    if ( gs_hShadowMapShader == VK_NULL_HANDLE
         || !fn_bCreateImage(C_eShadowMapFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                             VK_IMAGE_ASPECT_DEPTH_BIT, GLI_C_lHwShadowMapSize, GLI_C_lHwShadowMapSize, 1, 1,
                             &gs_hShadowMap, &gs_hShadowMapMemory, &gs_hShadowMapView) )
    {
        return;
    }
    /* the shaders compare its texels themselves: nearest, clamped */
    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = VK_FILTER_NEAREST;
    stSampler.minFilter = VK_FILTER_NEAREST;
    stSampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    stSampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &gs_hShadowMapSampler);

    /* the view (vertex), a cut-out's alpha (fragment, GLI_HwShadow.frag), a moving light's
       world position, far and near radius (its cube's faces) */
    a_stPush[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    a_stPush[0].offset = 0;
    a_stPush[0].size = 16 * sizeof(float);
    a_stPush[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    a_stPush[1].offset = 16 * sizeof(float);
    a_stPush[1].size = 9 * sizeof(float);
    a_hSetLayout[0] = gs_hSetLayout;
    a_hSetLayout[1] = gs_hHwSetLayout;
    memset(&stLayout, 0, sizeof(stLayout));
    stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    stLayout.setLayoutCount = 2;
    stLayout.pSetLayouts = a_hSetLayout;
    stLayout.pushConstantRangeCount = 2;
    stLayout.pPushConstantRanges = a_stPush;
    M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &gs_hShadowMapLayout);

    memset(a_stStage, 0, sizeof(a_stStage));
    a_stStage[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a_stStage[0].module = gs_hShadowMapShader;
    a_stStage[0].pName = "main";
    a_stStage[1] = a_stStage[0];
    a_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a_stStage[1].module = gs_hShadowMapFragmentShader;
    /* binding 1: a morph's end element (GLI_HwShadow.vert), the start's for any other draw */
    a_stBinding[0].binding = 0;
    a_stBinding[0].stride = (uint32_t)GLI_C_ulHwVertexBytes;
    a_stBinding[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    a_stBinding[1] = a_stBinding[0];
    a_stBinding[1].binding = 1;
    a_stAttribute[0].location = 0;
    a_stAttribute[0].binding = 0;
    a_stAttribute[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    a_stAttribute[0].offset = 0;
    a_stAttribute[1] = a_stAttribute[0];
    a_stAttribute[1].location = 5;
    a_stAttribute[1].binding = 1;
    a_stAttribute[2].location = 2;          /* the UV, for a cut-out caster */
    a_stAttribute[2].binding = 0;
    a_stAttribute[2].format = VK_FORMAT_R32G32_SFLOAT;
    a_stAttribute[2].offset = 24;
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    stVertexInput.vertexBindingDescriptionCount = 2;
    stVertexInput.pVertexBindingDescriptions = a_stBinding;
    stVertexInput.vertexAttributeDescriptionCount = 3;
    stVertexInput.pVertexAttributeDescriptions = a_stAttribute;
    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    stViewport.x = 0.0f;
    stViewport.y = 0.0f;
    stViewport.width = (float)GLI_C_lHwShadowMapSize;
    stViewport.height = (float)GLI_C_lHwShadowMapSize;
    stViewport.minDepth = 0.0f;
    stViewport.maxDepth = 1.0f;
    stScissor.offset.x = 0;
    stScissor.offset.y = 0;
    stScissor.extent.width = (uint32_t)GLI_C_lHwShadowMapSize;
    stScissor.extent.height = (uint32_t)GLI_C_lHwShadowMapSize;
    memset(&stViewportState, 0, sizeof(stViewportState));
    stViewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewportState.viewportCount = 1;
    stViewportState.pViewports = &stViewport;
    stViewportState.scissorCount = 1;
    stViewportState.pScissors = &stScissor;
    /* both faces; steep faces kept off the points they cover (as GL's glPolygonOffset(2, 4)) */
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.cullMode = VK_CULL_MODE_NONE;
    stRaster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    stRaster.depthBiasEnable = VK_TRUE;
    stRaster.depthBiasConstantFactor = 4.0f;
    stRaster.depthBiasSlopeFactor = 2.0f;
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    stDepth.depthTestEnable = VK_TRUE;
    stDepth.depthWriteEnable = VK_TRUE;
    stDepth.depthCompareOp = VK_COMPARE_OP_LESS;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.depthAttachmentFormat = eFormat;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    stInfo.pNext = &stRendering;
    stInfo.stageCount = 2;
    stInfo.pStages = a_stStage;
    stInfo.pVertexInputState = &stVertexInput;
    stInfo.pInputAssemblyState = &stAssembly;
    stInfo.pViewportState = &stViewportState;
    stInfo.pRasterizationState = &stRaster;
    stInfo.pMultisampleState = &stMultisample;
    stInfo.pDepthStencilState = &stDepth;
    stInfo.layout = gs_hShadowMapLayout;
    if ( M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &gs_hShadowMapPipeline) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: the shadow map's pipeline failed: no shadow map");
        gs_hShadowMapPipeline = VK_NULL_HANDLE;
        return;
    }
    /* the moving lights' cube faces: the same states but their shaders and size, no bias (the
       depth is the distance, written by the fragment shader) */
    a_stStage[0].module = gs_hPointShadowShader;
    a_stStage[1].module = gs_hPointShadowFragmentShader;
    stViewport.width = (float)C_lPointShadowSize;
    stViewport.height = (float)C_lPointShadowSize;
    stScissor.extent.width = (uint32_t)C_lPointShadowSize;
    stScissor.extent.height = (uint32_t)C_lPointShadowSize;
    stRaster.depthBiasEnable = VK_FALSE;
    if ( !fn_bCreatePointShadowMap()
         || M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &gs_hPointShadowPipeline) != VK_SUCCESS )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: the moving lights' shadow cubes failed: no shadow map");
        gs_hPointShadowPipeline = VK_NULL_HANDLE;
        fn_vDestroyShadowMap();
    }
}

static void fn_vDestroyShadowMap(void)
{
    long i;

    if ( gs_hPointShadowPipeline != VK_NULL_HANDLE )
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_hPointShadowPipeline, NULL);
    if ( gs_hPointShadowSampler != VK_NULL_HANDLE )
        M_VK(DestroySampler)(GLI_g_hVKDevice, gs_hPointShadowSampler, NULL);
    for ( i = 0 ; i < GLI_C_lHwNbPointShadows * 6 ; i++ )
    {
        if ( i < GLI_C_lHwNbPointShadows && gs_a_hPointShadowCube[i] != VK_NULL_HANDLE )
            M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_a_hPointShadowCube[i], NULL);
        if ( gs_a_hPointShadowFace[i] != VK_NULL_HANDLE )
            M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_a_hPointShadowFace[i], NULL);
    }
    if ( gs_hPointShadowMap != VK_NULL_HANDLE )
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hPointShadowMap, NULL);
    if ( gs_hPointShadowMemory != VK_NULL_HANDLE )
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hPointShadowMemory, NULL);
    if ( gs_hPointShadowShader != VK_NULL_HANDLE )
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hPointShadowShader, NULL);
    if ( gs_hPointShadowFragmentShader != VK_NULL_HANDLE )
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hPointShadowFragmentShader, NULL);
    memset(gs_a_hPointShadowCube, 0, sizeof(gs_a_hPointShadowCube));
    memset(gs_a_hPointShadowFace, 0, sizeof(gs_a_hPointShadowFace));
    gs_hPointShadowPipeline = VK_NULL_HANDLE;
    gs_hPointShadowSampler = VK_NULL_HANDLE;
    gs_hPointShadowMap = VK_NULL_HANDLE;
    gs_hPointShadowMemory = VK_NULL_HANDLE;
    gs_hPointShadowShader = gs_hPointShadowFragmentShader = VK_NULL_HANDLE;
    gs_bPointShadowLaidOut = 0;
    gs_lNbPointCasters = 0;
    if ( gs_hShadowMapPipeline != VK_NULL_HANDLE )
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_hShadowMapPipeline, NULL);
    if ( gs_hShadowMapLayout != VK_NULL_HANDLE )
        M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, gs_hShadowMapLayout, NULL);
    if ( gs_hShadowMapSampler != VK_NULL_HANDLE )
        M_VK(DestroySampler)(GLI_g_hVKDevice, gs_hShadowMapSampler, NULL);
    if ( gs_hShadowMapView != VK_NULL_HANDLE )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hShadowMapView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hShadowMap, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hShadowMapMemory, NULL);
    }
    if ( gs_hShadowMapShader != VK_NULL_HANDLE )
    {
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hShadowMapShader, NULL);
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwMapVertexShader, NULL);
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwPixelMapVertexShader, NULL);
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hTLMapFragmentShader, NULL);
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwMapFragmentShader, NULL);
    }
    if ( gs_hShadowMapFragmentShader != VK_NULL_HANDLE )
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hShadowMapFragmentShader, NULL);
    gs_hShadowMapFragmentShader = VK_NULL_HANDLE;
    gs_hShadowMapPipeline = VK_NULL_HANDLE;
    gs_hShadowMapLayout = VK_NULL_HANDLE;
    gs_hShadowMapSampler = VK_NULL_HANDLE;
    gs_hShadowMapView = VK_NULL_HANDLE;
    gs_hShadowMap = VK_NULL_HANDLE;
    gs_hShadowMapMemory = VK_NULL_HANDLE;
    gs_hShadowMapShader = gs_hHwMapVertexShader = gs_hHwPixelMapVertexShader = VK_NULL_HANDLE;
    gs_hTLMapFragmentShader = gs_hHwMapFragmentShader = VK_NULL_HANDLE;
    gs_bShadowMapLaidOut = 0;
    gs_bShadowMapOpen = 0;
}

static void fn_vCreateHwData(void)
{
    VkDescriptorPoolSize a_stPoolSize[5];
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
    a_stPoolSize[2].type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    a_stPoolSize[2].descriptorCount = C_lNbFrames;
    memset(&stPool, 0, sizeof(stPool));
    stPool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    stPool.maxSets = C_lNbFrames;
    stPool.poolSizeCount = (gs_hHwShadowFragmentShader != VK_NULL_HANDLE) ? 3 : 2;
    if ( gs_hShadowMapShader != VK_NULL_HANDLE )
    {
        /* the shadow map and its view, the moving lights' cubes and their lights */
        a_stPoolSize[stPool.poolSizeCount].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        a_stPoolSize[stPool.poolSizeCount].descriptorCount = (1 + GLI_C_lHwNbPointShadows) * C_lNbFrames;
        a_stPoolSize[stPool.poolSizeCount + 1].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        a_stPoolSize[stPool.poolSizeCount + 1].descriptorCount = 2 * C_lNbFrames;
        stPool.poolSizeCount += 2;
    }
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
        stCheck.range = C_ulHwDataSize;     /* the counts, and the records a ray's hit reads (VKL4c) */
        stWrite.dstBinding = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        stWrite.pBufferInfo = &stCheck;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        memset(p_vData, 0, C_ulHwCheckBytes + C_ulHwShadowViewBytes);
        if ( gs_hShadowMapView != VK_NULL_HANDLE )
        {
            VkDescriptorImageInfo stImage;
            VkDescriptorBufferInfo stView;
            long lCube;

            stImage.sampler = gs_hShadowMapSampler;
            stImage.imageView = gs_hShadowMapView;
            stImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            stWrite.dstBinding = 3;
            stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            stWrite.pBufferInfo = NULL;
            stWrite.pImageInfo = &stImage;
            M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
            stView.buffer = p_stFrame->hHwBuffer;
            stView.offset = C_ulHwCheckBytes;
            stView.range = sizeof(GLI_tdstVKShadowView);
            stWrite.dstBinding = 4;
            stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            stWrite.pBufferInfo = &stView;
            stWrite.pImageInfo = NULL;
            M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
            /* the moving lights' cubes (bindings 5, 6) and their lights (7) */
            for ( lCube = 0 ; lCube < GLI_C_lHwNbPointShadows ; lCube++ )
            {
                stImage.sampler = gs_hPointShadowSampler;
                stImage.imageView = gs_a_hPointShadowCube[lCube];
                stWrite.dstBinding = (uint32_t)(5 + lCube);
                stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                stWrite.pBufferInfo = NULL;
                stWrite.pImageInfo = &stImage;
                M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
            }
            stView.offset = C_ulHwPointShadowOffset;
            stView.range = GLI_C_lHwNbPointShadows * 4 * sizeof(float);
            stWrite.dstBinding = 7;
            stWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            stWrite.pBufferInfo = &stView;
            stWrite.pImageInfo = NULL;
            M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        }
        ((uint32_t *)p_vData)[10] = gs_bHitCheck ? 1u : 0u;
        p_stFrame->p_ucHwData = (unsigned char *)p_vData;
    }
}

long __cdecl GLI_VK_fn_bInitRenderer(void)
{
    VkDescriptorSetLayoutBinding stBinding;
    VkDescriptorSetLayoutBinding a_stHwBinding[8];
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
    /* the tone map: a floating-point target drawn into, blended, then read by the pass */
    {
        VkFormatProperties stFormat;
        VkFormatFeatureFlags ulNeeds = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT
                                       | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;

        M_VK(GetPhysicalDeviceFormatProperties)(GLI_g_hVKPhysicalDevice, C_eToneMapFormat, &stFormat);
        gs_lToneMapLimit = ((stFormat.optimalTilingFeatures & ulNeeds) == ulNeeds) ? 1 : 0;
        /* the bloom's mips made by blits */
        ulNeeds = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        gs_lBloomLimit = (gs_lToneMapLimit && (stFormat.optimalTilingFeatures & ulNeeds) == ulNeeds) ? 1 : 0;
        GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityToneMap, gs_lToneMapLimit);
        GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityBloom, gs_lBloomLimit);
    }
    gs_eTargetFormat = gs_eColorFormat;
    gs_lToneMap = 0;
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityPixelLighting, 1);
    gs_hVertexShader = fn_hCreateShader(gs_a_ulTLVertexShader, sizeof(gs_a_ulTLVertexShader));
    gs_hFragmentShader = fn_hCreateShader(gs_a_ulTLFragmentShader, sizeof(gs_a_ulTLFragmentShader));
    /* the lighting check: the shader that compares its lighting with the CPU's */
    gs_bHwCheck = SDL_getenv("R2_VK_LIGHTCHECK") != NULL && GLI_g_bVKVertexStores;
    gs_bHitCheck = SDL_getenv("R2_VK_HITCHECK") != NULL;
    memset(gs_a_ulHwCheck, 0, sizeof(gs_a_ulHwCheck));
    gs_hHwVertexShader = gs_bHwCheck ? fn_hCreateShader(gs_a_ulHwElementCheckShader, sizeof(gs_a_ulHwElementCheckShader))
                                     : fn_hCreateShader(gs_a_ulHwElementShader, sizeof(gs_a_ulHwElementShader));
    gs_hToneMapVertexShader = fn_hCreateShader(gs_a_ulToneMapVertexShader, sizeof(gs_a_ulToneMapVertexShader));
    gs_hHwPixelVertexShader = fn_hCreateShader(gs_a_ulHwElementPixelShader, sizeof(gs_a_ulHwElementPixelShader));
    gs_hHwFragmentShader = fn_hCreateShader(gs_a_ulHwFragmentShader, sizeof(gs_a_ulHwFragmentShader));
    gs_hHwShadowFragmentShader = VK_NULL_HANDLE;
#if defined(WIDE_POINTERS)
    if ( GLI_g_bVKRayQuery )
    {
        gs_hHwShadowFragmentShader = fn_hCreateShader(gs_a_ulHwShadowFragmentShader, sizeof(gs_a_ulHwShadowFragmentShader));
    }
#endif /* WIDE_POINTERS */
    /* the shadow map's shaders: where the shadows are not ray traced (no ray queries, or
       per-pixel lighting off); all or none */
    gs_hShadowMapShader = fn_hCreateShader(gs_a_ulShadowMapShader, sizeof(gs_a_ulShadowMapShader));
    gs_hHwMapVertexShader = fn_hCreateShader(gs_a_ulHwElementMapShader, sizeof(gs_a_ulHwElementMapShader));
    gs_hHwPixelMapVertexShader = fn_hCreateShader(gs_a_ulHwElementPixelMapShader, sizeof(gs_a_ulHwElementPixelMapShader));
    gs_hTLMapFragmentShader = fn_hCreateShader(gs_a_ulTLMapFragmentShader, sizeof(gs_a_ulTLMapFragmentShader));
    gs_hHwMapFragmentShader = fn_hCreateShader(gs_a_ulHwMapFragmentShader, sizeof(gs_a_ulHwMapFragmentShader));
    gs_hShadowMapFragmentShader = fn_hCreateShader(gs_a_ulShadowMapFragmentShader, sizeof(gs_a_ulShadowMapFragmentShader));
    gs_hPointShadowShader = fn_hCreateShader(gs_a_ulPointShadowShader, sizeof(gs_a_ulPointShadowShader));
    gs_hPointShadowFragmentShader = fn_hCreateShader(gs_a_ulPointShadowFragmentShader, sizeof(gs_a_ulPointShadowFragmentShader));
    if ( gs_hShadowMapShader == VK_NULL_HANDLE || gs_hHwMapVertexShader == VK_NULL_HANDLE
         || gs_hHwPixelMapVertexShader == VK_NULL_HANDLE || gs_hTLMapFragmentShader == VK_NULL_HANDLE
         || gs_hHwMapFragmentShader == VK_NULL_HANDLE || gs_hShadowMapFragmentShader == VK_NULL_HANDLE
         || gs_hPointShadowShader == VK_NULL_HANDLE || gs_hPointShadowFragmentShader == VK_NULL_HANDLE )
    {
        SDL_Log("GliVK: the shadow map's shaders failed: no shadow map");
        fn_vDestroyShadowMap();
    }
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityShadows, (gs_hHwShadowFragmentShader != VK_NULL_HANDLE
                                                || gs_hShadowMapShader != VK_NULL_HANDLE) ? 1 : 0);
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityAmbientOcclusion, (gs_hHwShadowFragmentShader != VK_NULL_HANDLE) ? 1 : 0);
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityGlobalIllumination, (gs_hHwShadowFragmentShader != VK_NULL_HANDLE) ? 1 : 0);
    gs_hToneMapFragmentShader = fn_hCreateShader(gs_a_ulToneMapFragmentShader, sizeof(gs_a_ulToneMapFragmentShader));
    gs_hBloomFragmentShader = fn_hCreateShader(gs_a_ulBloomFragmentShader, sizeof(gs_a_ulBloomFragmentShader));
    gs_hToneMapBloomFragmentShader = fn_hCreateShader(gs_a_ulToneMapBloomFragmentShader, sizeof(gs_a_ulToneMapBloomFragmentShader));
    if ( gs_hBloomFragmentShader == VK_NULL_HANDLE || gs_hToneMapBloomFragmentShader == VK_NULL_HANDLE )
    {
        gs_lBloomLimit = 0;
    }
    if ( gs_hVertexShader == VK_NULL_HANDLE || gs_hFragmentShader == VK_NULL_HANDLE || gs_hHwVertexShader == VK_NULL_HANDLE
         || gs_hToneMapVertexShader == VK_NULL_HANDLE || gs_hToneMapFragmentShader == VK_NULL_HANDLE
         || gs_hHwPixelVertexShader == VK_NULL_HANDLE || gs_hHwFragmentShader == VK_NULL_HANDLE )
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
    a_stHwBinding[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;   /* per-pixel lighting */
    a_stHwBinding[1] = a_stHwBinding[0];
    a_stHwBinding[1].binding = 1;
    a_stHwBinding[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    /* the frame's top-level structure, where ray queries cast the shadows */
    a_stHwBinding[2] = a_stHwBinding[1];
    a_stHwBinding[2].binding = 2;
    a_stHwBinding[2].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    a_stHwBinding[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    stSetLayout.bindingCount = (gs_hHwShadowFragmentShader != VK_NULL_HANDLE) ? 3 : 2;
    if ( gs_hShadowMapShader != VK_NULL_HANDLE )
    {
        /* the shadow map, and its view (the frame's per-draw data, written at the submission) */
        a_stHwBinding[stSetLayout.bindingCount] = a_stHwBinding[0];
        a_stHwBinding[stSetLayout.bindingCount].binding = 3;
        a_stHwBinding[stSetLayout.bindingCount].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        a_stHwBinding[stSetLayout.bindingCount + 1] = a_stHwBinding[0];
        a_stHwBinding[stSetLayout.bindingCount + 1].binding = 4;
        a_stHwBinding[stSetLayout.bindingCount + 1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        /* the moving lights' cubes and their lights (the same data, written at the submission) */
        a_stHwBinding[stSetLayout.bindingCount + 2] = a_stHwBinding[stSetLayout.bindingCount];
        a_stHwBinding[stSetLayout.bindingCount + 2].binding = 5;
        a_stHwBinding[stSetLayout.bindingCount + 3] = a_stHwBinding[stSetLayout.bindingCount];
        a_stHwBinding[stSetLayout.bindingCount + 3].binding = 6;
        a_stHwBinding[stSetLayout.bindingCount + 4] = a_stHwBinding[stSetLayout.bindingCount + 1];
        a_stHwBinding[stSetLayout.bindingCount + 4].binding = 7;
        stSetLayout.bindingCount += 5;
    }
    stSetLayout.pBindings = a_stHwBinding;
    M_VK(CreateDescriptorSetLayout)(GLI_g_hVKDevice, &stSetLayout, NULL, &gs_hHwSetLayout);
    a_hSetLayout[0] = gs_hSetLayout;
    a_hSetLayout[1] = gs_hHwSetLayout;

    /* a set per texture and sampler used (0x400 texture slots of the engine, the white and
       the bitmap textures; a sampler per address mode and anisotropy), and the tone map's */
    stPoolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    stPoolSize.descriptorCount = (0x400 + 2) * C_lVKNbSamplers + 2;   /* the tone map's, the bloom's */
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
        M_VK(AllocateCommandBuffers)(GLI_g_hVKDevice, &stCommands, &gs_a_stFrame[i].hShadowCommands);
        M_VK(CreateFence)(GLI_g_hVKDevice, &stFence, NULL, &gs_a_stFrame[i].hFence);
        M_VK(CreateSemaphore)(GLI_g_hVKDevice, &stSemaphore, NULL, &gs_a_stFrame[i].hAcquired);
    }
    fn_vCreateShadowMap();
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
    fn_vDestroyShadowMap();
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
    if ( gs_hToneMapPipeline != VK_NULL_HANDLE )
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_hToneMapPipeline, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hToneMapVertexShader, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hToneMapFragmentShader, NULL);
    gs_hToneMapPipeline = VK_NULL_HANDLE;
    gs_hToneMapVertexShader = VK_NULL_HANDLE;
    gs_hToneMapFragmentShader = VK_NULL_HANDLE;
    gs_hToneMapSet = VK_NULL_HANDLE;    /* freed with its pool */
    if ( gs_hBloomPipeline != VK_NULL_HANDLE )
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_hBloomPipeline, NULL);
    if ( gs_hToneMapBloomPipeline != VK_NULL_HANDLE )
        M_VK(DestroyPipeline)(GLI_g_hVKDevice, gs_hToneMapBloomPipeline, NULL);
    if ( gs_hBloomLayout != VK_NULL_HANDLE )
        M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, gs_hBloomLayout, NULL);
    if ( gs_hBloomFragmentShader != VK_NULL_HANDLE )
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hBloomFragmentShader, NULL);
    if ( gs_hToneMapBloomFragmentShader != VK_NULL_HANDLE )
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hToneMapBloomFragmentShader, NULL);
    gs_hBloomPipeline = gs_hToneMapBloomPipeline = VK_NULL_HANDLE;
    gs_hBloomLayout = VK_NULL_HANDLE;
    gs_hBloomFragmentShader = gs_hToneMapBloomFragmentShader = VK_NULL_HANDLE;
    gs_hBloomSet = VK_NULL_HANDLE;      /* freed with its pool */
    if ( gs_hHwDescriptorPool != VK_NULL_HANDLE )
        M_VK(DestroyDescriptorPool)(GLI_g_hVKDevice, gs_hHwDescriptorPool, NULL);
    M_VK(DestroyDescriptorSetLayout)(GLI_g_hVKDevice, gs_hHwSetLayout, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwVertexShader, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwPixelVertexShader, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwFragmentShader, NULL);
    if ( gs_hHwShadowFragmentShader != VK_NULL_HANDLE )
    {
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, gs_hHwShadowFragmentShader, NULL);
        gs_hHwShadowFragmentShader = VK_NULL_HANDLE;
    }
    gs_hHwPixelVertexShader = VK_NULL_HANDLE;
    gs_hHwFragmentShader = VK_NULL_HANDLE;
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

static void fn_vBeginRendering(long bClear)
{
    VkCommandBuffer hCommands = gs_a_stFrame[gs_lFrame].hCommands;
    VkRenderingAttachmentInfo stColor, stDepth;
    VkRenderingInfo stInfo;
    VkViewport stViewport;
    VkRect2D stScissor;

    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = gs_hTargetView;
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    stColor.clearValue.color.float32[3] = 1.0f;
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
    stDepth.loadOp = bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    stDepth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    stDepth.clearValue.depthStencil.depth = 0.0f;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = gs_stRenderExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    stInfo.pDepthAttachment = &stDepth;
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    gs_bRendering = 1;

    /* the shaders move the vertices by the Direct3D 6 driver's half pixel in
       the window's pixels (pixel centres on whole coordinates); at another render scale the
       target's pixels take half a target pixel instead, so its first column and row are
       covered as at the window's size (nothing moves at 1x) */
    stViewport.x = 0.5f - 0.5f * (float)gs_stRenderExtent.width / (float)gs_stExtent.width;
    stViewport.y = 0.5f - 0.5f * (float)gs_stRenderExtent.height / (float)gs_stExtent.height;
    stViewport.width = (float)gs_stRenderExtent.width;
    stViewport.height = (float)gs_stRenderExtent.height;
    stViewport.minDepth = 0.0f;
    stViewport.maxDepth = 1.0f;
    stScissor.offset.x = 0;
    stScissor.offset.y = 0;
    stScissor.extent = gs_stRenderExtent;
    M_VK(CmdSetViewport)(hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
    gs_bScissorClipped = 0;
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

static void fn_vElementBuffers(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkBuffer hEndBuffer,
                               VkDeviceSize ulEndVertexOffset, VkBuffer *a_hBuffer, VkDeviceSize *a_ulOffset);

/* the submission's shadow commands begun, once */
static void fn_vOpenShadowCommands(GLI_tdstVKFrame *p_stFrame)
{
    VkCommandBufferBeginInfo stBegin;

    if ( gs_bShadowCommandsOpen )
    {
        return;
    }
    M_VK(ResetCommandBuffer)(p_stFrame->hShadowCommands, 0);
    memset(&stBegin, 0, sizeof(stBegin));
    stBegin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    stBegin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    M_VK(BeginCommandBuffer)(p_stFrame->hShadowCommands, &stBegin);
    gs_bShadowCommandsOpen = 1;
}

/* a caster's texture and alpha reference: a cut-out (alpha test, colour key, a texture with
   alpha) casts the texels the element shader keeps; anything else every texel (below 0) */
static VkDescriptorSet fn_hCasterTexture(float *p_xAlphaRef)
{
    VkDescriptorSet hSet = gs_stWhite.a_hSet[0];

    *p_xAlphaRef = -1.0f;
    if ( gs_p_stTexture != NULL && gs_p_stTexture->bAlphaFormat
         && (gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] || gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE]) )
    {
        long lAddress = ((gs_a_ulStageState[GLI_D3DTSS_ADDRESSU] == GLI_D3DTADDRESS_CLAMP) ? 2 : 0)
                      | ((gs_a_ulStageState[GLI_D3DTSS_ADDRESSV] == GLI_D3DTADDRESS_CLAMP) ? 1 : 0);

        hSet = GLI_fn_hGetTextureSet(gs_p_stTexture, lAddress);
        *p_xAlphaRef = 0.5f / 255.0f;
        if ( gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE]
             && (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f > *p_xAlphaRef )
        {
            *p_xAlphaRef = (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f;
        }
    }
    return hSet;
}

/* the moving lights' cubes of the submission: per light with a caster, each face cleared and
   drawn from the casters that may show in it (as the OpenGL driver's); the lights the
   elements' shader reads written (far 0: no cube). The image is made shader-readable once
   before any cube is drawn (the shader reads none then, but its binding is there) */
static void fn_vDrawPointShadows(GLI_tdstVKFrame *p_stFrame)
{
    float (*a_a4_xLight)[4] = (float (*)[4])(p_stFrame->p_ucHwData + C_ulHwPointShadowOffset);
    VkCommandBuffer hCommands = p_stFrame->hShadowCommands;
    long a_bCasts[GLI_C_lHwNbPointShadows];
    long lLight, lFace, i, bAny = 0;

    memset(a_a4_xLight, 0, GLI_C_lHwNbPointShadows * 4 * sizeof(float));
    if ( gs_hPointShadowPipeline == VK_NULL_HANDLE )
    {
        return;
    }
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        a_bCasts[lLight] = 0;
        for ( i = 0 ; i < gs_lNbPointCasters && !a_bCasts[lLight] ; i++ )
        {
            a_bCasts[lLight] = gs_a_stPointCaster[i].a_ucFaces[lLight] != 0;
        }
        bAny |= a_bCasts[lLight];
    }
    if ( !bAny )
    {
        if ( !gs_bPointShadowLaidOut )
        {
            fn_vOpenShadowCommands(p_stFrame);
            fn_vImageBarrier(hCommands, gs_hPointShadowMap, VK_IMAGE_ASPECT_DEPTH_BIT,
                             VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                             VK_PIPELINE_STAGE_2_NONE, 0,
                             VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
            gs_bPointShadowLaidOut = 1;
        }
        gs_lNbPointCasters = 0;
        return;
    }
    fn_vOpenShadowCommands(p_stFrame);
    /* after the reads of the last cubes (the frames before, on the same queue) */
    fn_vImageBarrier(hCommands, gs_hPointShadowMap, VK_IMAGE_ASPECT_DEPTH_BIT,
                     VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                     VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                     VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        float a5_xLight[5];

        if ( !a_bCasts[lLight] )
        {
            continue;
        }
        memcpy(a5_xLight, gs_a_a4_xPointShadow[lLight], 4 * sizeof(float));
        a5_xLight[4] = gs_a_xPointShadowNear[lLight];
        for ( lFace = 0 ; lFace < 6 ; lFace++ )
        {
            VkRenderingAttachmentInfo stDepth;
            VkRenderingInfo stInfo;
            float a16_xFace[16];

            memset(&stDepth, 0, sizeof(stDepth));
            stDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            stDepth.imageView = gs_a_hPointShadowFace[6 * lLight + lFace];
            stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
            stDepth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            stDepth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            stDepth.clearValue.depthStencil.depth = 1.0f;
            memset(&stInfo, 0, sizeof(stInfo));
            stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
            stInfo.renderArea.extent.width = (uint32_t)C_lPointShadowSize;
            stInfo.renderArea.extent.height = (uint32_t)C_lPointShadowSize;
            stInfo.layerCount = 1;
            stInfo.pDepthAttachment = &stDepth;
            M_VK(CmdBeginRendering)(hCommands, &stInfo);
            M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hPointShadowPipeline);
            GLI_fn_vHwPointShadowFace(gs_a_a4_xPointShadow[lLight], lFace, a16_xFace);
            M_VK(CmdPushConstants)(hCommands, gs_hShadowMapLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, 16 * sizeof(float), a16_xFace);
            M_VK(CmdPushConstants)(hCommands, gs_hShadowMapLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 20 * sizeof(float),
                                   sizeof(a5_xLight), a5_xLight);
            for ( i = 0 ; i < gs_lNbPointCasters ; i++ )
            {
                const GLI_tdstVKPointCaster *p_stCaster = &gs_a_stPointCaster[i];
                VkBuffer a_hBuffer[2];
                VkDeviceSize a_ulOffset[2];

                if ( (p_stCaster->a_ucFaces[lLight] & (1u << lFace)) == 0 )
                {
                    continue;
                }
                M_VK(CmdPushConstants)(hCommands, gs_hShadowMapLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 16 * sizeof(float),
                                       sizeof(float), &p_stCaster->xAlphaRef);
                M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hShadowMapLayout, 0, 1,
                                            &p_stCaster->hSet, 0, NULL);
                M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hShadowMapLayout, 1, 1,
                                            &p_stFrame->hHwSet, 1, &p_stCaster->ulDataOffset);
                fn_vElementBuffers(p_stCaster->hBuffer, p_stCaster->ulVertexOffset, p_stCaster->hEndBuffer,
                                   p_stCaster->ulEndVertexOffset, a_hBuffer, a_ulOffset);
                M_VK(CmdBindVertexBuffers)(hCommands, 0, 2, a_hBuffer, a_ulOffset);
                M_VK(CmdBindIndexBuffer)(hCommands, p_stCaster->hBuffer, p_stCaster->ulIndexOffset, VK_INDEX_TYPE_UINT16);
                M_VK(CmdDrawIndexed)(hCommands, p_stCaster->ulNbIndices, 1, 0, 0, 0);
            }
            M_VK(CmdEndRendering)(hCommands);
        }
        memcpy(a_a4_xLight[lLight], gs_a_a4_xPointShadow[lLight], 4 * sizeof(float));
    }
    fn_vImageBarrier(hCommands, gs_hPointShadowMap, VK_IMAGE_ASPECT_DEPTH_BIT,
                     VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gs_bPointShadowLaidOut = 1;
    gs_lNbPointCasters = 0;
}

/* the shadow commands of the submission ended and put in its list, before the frame's: the
   actors' map, the moving lights' cubes; the views the elements' shaders read written (drawn
   or not) */
static void fn_vCloseShadowMap(GLI_tdstVKFrame *p_stFrame, VkCommandBufferSubmitInfo *a_stCommands, long *p_lNbCommands)
{
    GLI_tdstVKShadowView *p_stView;

    if ( gs_hShadowMapPipeline == VK_NULL_HANDLE || p_stFrame->p_ucHwData == NULL )
    {
        return;
    }
    p_stView = (GLI_tdstVKShadowView *)(p_stFrame->p_ucHwData + C_ulHwCheckBytes);
    if ( gs_bShadowMapOpen )
    {
        M_VK(CmdEndRendering)(p_stFrame->hShadowCommands);
        fn_vImageBarrier(p_stFrame->hShadowCommands, gs_hShadowMap, VK_IMAGE_ASPECT_DEPTH_BIT,
                         VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                         VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                         VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        gs_stShadowView.a4_lCount[0] = 1;
        memcpy(p_stView, &gs_stShadowView, sizeof(gs_stShadowView));
        gs_bShadowMapOpen = 0;
        gs_bShadowMapLaidOut = 1;
    }
    else
    {
        p_stView->a4_lCount[0] = 0;
    }
    fn_vDrawPointShadows(p_stFrame);
    if ( gs_bShadowCommandsOpen )
    {
        M_VK(EndCommandBuffer)(p_stFrame->hShadowCommands);
        memset(&a_stCommands[*p_lNbCommands], 0, sizeof(a_stCommands[*p_lNbCommands]));
        a_stCommands[*p_lNbCommands].sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        a_stCommands[*p_lNbCommands].commandBuffer = p_stFrame->hShadowCommands;
        (*p_lNbCommands)++;
        gs_bShadowCommandsOpen = 0;
    }
}

void __cdecl GLI_VK_fn_vSetShadowView(const float *a16_xShadow)
{
    memcpy(gs_a16_xShadow, a16_xShadow, sizeof(gs_a16_xShadow));
}

/* the lights whose far radius is above the cube's near plane have a cube */
void __cdecl GLI_VK_fn_vSetPointShadows(const float *a_xLights, const float *a_xNear)
{
    long lLight;

    memcpy(gs_a_a4_xPointShadow, a_xLights, sizeof(gs_a_a4_xPointShadow));
    memcpy(gs_a_xPointShadowNear, a_xNear, sizeof(gs_a_xPointShadowNear));
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        if ( !(gs_a_a4_xPointShadow[lLight][3] > GLI_C_xHwPointShadowNear) )
        {
            gs_a_a4_xPointShadow[lLight][3] = 0.0f;
        }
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

void __cdecl GLI_fn_vDrawHwCaster(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkDeviceSize ulIndexOffset,
                                  VkBuffer hEndBuffer, VkDeviceSize ulEndVertexOffset,
                                  uint32_t ulNbIndices, uint32_t ulDataOffset, const float *a16_xObject,
                                  const float *a4_xSphere)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    VkCommandBuffer hCommands = p_stFrame->hShadowCommands;
    VkBuffer a_hBuffer[2];
    VkDeviceSize a_ulOffset[2];
    VkDescriptorSet hSet;
    float xAlphaRef;

    if ( gs_hShadowMapPipeline == VK_NULL_HANDLE || gs_bShadows || gs_a16_xShadow[15] == 0.0f || !gs_bFrameOpen )
    {
        return;
    }
    if ( !gs_bShadowMapOpen )
    {
        /* the submission's first caster: the map cleared, the view's centre on whole texels */
        VkRenderingAttachmentInfo stDepth;
        VkRenderingInfo stInfo;

        memcpy(gs_stShadowView.a16_xShadow, gs_a16_xShadow, sizeof(gs_a16_xShadow));
        GLI_fn_vHwSnapShadowView(gs_stShadowView.a16_xShadow);
        gs_stShadowView.a4_lCount[1] = 0;
        fn_vOpenShadowCommands(p_stFrame);
        /* after the reads of the last map (the frames before, on the same queue) */
        fn_vImageBarrier(hCommands, gs_hShadowMap, VK_IMAGE_ASPECT_DEPTH_BIT,
                         VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                         VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                         VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                         VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
        memset(&stDepth, 0, sizeof(stDepth));
        stDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        stDepth.imageView = gs_hShadowMapView;
        stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        stDepth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        stDepth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        stDepth.clearValue.depthStencil.depth = 1.0f;
        memset(&stInfo, 0, sizeof(stInfo));
        stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        stInfo.renderArea.extent.width = (uint32_t)GLI_C_lHwShadowMapSize;
        stInfo.renderArea.extent.height = (uint32_t)GLI_C_lHwShadowMapSize;
        stInfo.layerCount = 1;
        stInfo.pDepthAttachment = &stDepth;
        M_VK(CmdBeginRendering)(hCommands, &stInfo);
        M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hShadowMapPipeline);
        M_VK(CmdPushConstants)(hCommands, gs_hShadowMapLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, 16 * sizeof(float),
                               gs_stShadowView.a16_xShadow);
        gs_bShadowMapOpen = 1;
    }
    hSet = fn_hCasterTexture(&xAlphaRef);
    M_VK(CmdPushConstants)(hCommands, gs_hShadowMapLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 16 * sizeof(float),
                           sizeof(float), &xAlphaRef);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hShadowMapLayout, 0, 1, &hSet, 0, NULL);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hShadowMapLayout, 1, 1,
                                &p_stFrame->hHwSet, 1, &ulDataOffset);
    fn_vElementBuffers(hBuffer, ulVertexOffset, hEndBuffer, ulEndVertexOffset, a_hBuffer, a_ulOffset);
    M_VK(CmdBindVertexBuffers)(hCommands, 0, 2, a_hBuffer, a_ulOffset);
    M_VK(CmdBindIndexBuffer)(hCommands, hBuffer, ulIndexOffset, VK_INDEX_TYPE_UINT16);
    M_VK(CmdDrawIndexed)(hCommands, ulNbIndices, 1, 0, 0, 0);
    gs_stShadowView.a4_lCount[1] = (int32_t)GLI_fn_lHwAddShadowRect(gs_stShadowView.a_a4_xRect, gs_stShadowView.a4_lCount[1],
                                                                    a16_xObject, a4_xSphere, gs_stShadowView.a16_xShadow);
}

/* a drawn element near a moving light kept for its cube (fn_vDrawPointShadows), with the
   faces its bounding sphere may show in; where the shadows are not ray traced and the lighting
   is per pixel (the cubes are read per pixel) */
void __cdecl GLI_fn_vDrawHwPointCaster(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkDeviceSize ulIndexOffset,
                                       VkBuffer hEndBuffer, VkDeviceSize ulEndVertexOffset,
                                       uint32_t ulNbIndices, uint32_t ulDataOffset, const float *a16_xObject,
                                       const float *a4_xSphere)
{
    GLI_tdstVKPointCaster *p_stCaster;
    unsigned long a_ulFaces[GLI_C_lHwNbPointShadows];
    long lLight, bAny = 0;

    if ( gs_hPointShadowPipeline == VK_NULL_HANDLE || gs_bShadows || !gs_bPixelLighting || !gs_bFrameOpen
         || gs_lNbPointCasters >= C_lNbPointCasters )
    {
        return;
    }
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        a_ulFaces[lLight] = gs_a_a4_xPointShadow[lLight][3] > 0.0f
                            ? GLI_fn_ulHwSphereLightFaces(a16_xObject, a4_xSphere, gs_a_a4_xPointShadow[lLight]) : 0;
        bAny |= a_ulFaces[lLight] != 0;
    }
    if ( !bAny )
    {
        return;
    }
    p_stCaster = &gs_a_stPointCaster[gs_lNbPointCasters++];
    p_stCaster->hBuffer = hBuffer;
    p_stCaster->hEndBuffer = hEndBuffer;
    p_stCaster->ulVertexOffset = ulVertexOffset;
    p_stCaster->ulIndexOffset = ulIndexOffset;
    p_stCaster->ulEndVertexOffset = ulEndVertexOffset;
    p_stCaster->ulNbIndices = ulNbIndices;
    p_stCaster->ulDataOffset = ulDataOffset;
    p_stCaster->hSet = fn_hCasterTexture(&p_stCaster->xAlphaRef);
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        p_stCaster->a_ucFaces[lLight] = (unsigned char)a_ulFaces[lLight];
    }
}

/* the frame's command buffer sent: waits for the acquired image on its first submission,
   signals the image's semaphore when it goes to the present; the frame's fence */
static void fn_vSubmit(long bPresent)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    VkSemaphoreSubmitInfo stWait, stSignal;
    VkCommandBufferSubmitInfo a_stCommands[3];
    VkSubmitInfo2 stInfo;
    long lNbCommands = 0;

    /* the elements made since the last submission (vk_hw.c): their copies sent and done
       before the frame that may draw them */
    GLI_VK_fn_vReportHwElements();
#if defined(WIDE_POINTERS)
    {
        /* the top-level structure of this submission's hardware draws, built before them */
        VkCommandBuffer hScene = GLI_fn_hRecordHwScene(gs_lFrame);

        if ( hScene != VK_NULL_HANDLE )
        {
            memset(&a_stCommands[lNbCommands], 0, sizeof(a_stCommands[lNbCommands]));
            a_stCommands[lNbCommands].sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
            a_stCommands[lNbCommands].commandBuffer = hScene;
            lNbCommands++;
        }
    }
#endif /* WIDE_POINTERS */
    fn_vCloseShadowMap(p_stFrame, a_stCommands, &lNbCommands);
    if ( gs_bHwCheck || gs_bShadows )
    {
        /* the lighting check's counts and the shadow rays' to the host */
        VkMemoryBarrier2 stMemory;
        VkDependencyInfo stDependency;

        memset(&stMemory, 0, sizeof(stMemory));
        stMemory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
        stMemory.srcStageMask = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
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
    stWait.stageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;   /* the swapchain image is only copied (blitted) into */
    memset(&stSignal, 0, sizeof(stSignal));
    stSignal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    stSignal.semaphore = gs_a_hRendered[gs_ulImage];
    stSignal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    memset(&a_stCommands[lNbCommands], 0, sizeof(a_stCommands[lNbCommands]));
    a_stCommands[lNbCommands].sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    a_stCommands[lNbCommands].commandBuffer = p_stFrame->hCommands;
    lNbCommands++;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    stInfo.waitSemaphoreInfoCount = gs_bAcquireWaited ? 0 : 1;
    stInfo.pWaitSemaphoreInfos = &stWait;
    stInfo.commandBufferInfoCount = (uint32_t)lNbCommands;
    stInfo.pCommandBufferInfos = a_stCommands;
    stInfo.signalSemaphoreInfoCount = bPresent ? 1 : 0;
    stInfo.pSignalSemaphoreInfos = &stSignal;
    M_VK(QueueSubmit2)(GLI_g_hVKQueue, 1, &stInfo, p_stFrame->hFence);
    gs_bAcquireWaited = 1;
}

/* the command buffer of the frame begun (again), nothing bound; the frame's top-level
   structure made and held by its set (done with its last submission: after its fence) */
/* The GPU time of a frame's commands (R2_VK_GPUTIME, a measurement aid): the time between a
   timestamp at their start and one after their last; the frame's top-level structure build,
   in a command buffer of its own before them, is not in it */
static void fn_vStartGpuTime(GLI_tdstVKFrame *p_stFrame)
{
    if ( gs_bGpuTime < 0 )
    {
        gs_bGpuTime = SDL_getenv("R2_VK_GPUTIME") != NULL && GLI_g_stVKDeviceProperties.limits.timestampPeriod > 0.0f;
    }
    if ( !gs_bGpuTime )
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

/* a frame's GPU time, done (its fence): added up, logged every C_lGpuTimeFrames frames */
static void fn_vReadGpuTime(GLI_tdstVKFrame *p_stFrame)
{
    uint64_t a_ulTime[4];
    double dTime;

    if ( p_stFrame->hTimes == VK_NULL_HANDLE
         || M_VK(GetQueryPoolResults)(GLI_g_hVKDevice, p_stFrame->hTimes, 0, 2, sizeof(a_ulTime), a_ulTime,
                                      2 * sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT) != VK_SUCCESS
         || a_ulTime[1] == 0 || a_ulTime[3] == 0 )
    {
        return;
    }
    dTime = (double)(a_ulTime[2] - a_ulTime[0]) * GLI_g_stVKDeviceProperties.limits.timestampPeriod * 1e-6;
    gs_dGpuTimeSum += dTime;
    if ( dTime > gs_dGpuTimeMax )
    {
        gs_dGpuTimeMax = dTime;
    }
    if ( ++gs_lGpuTimeFrames == C_lGpuTimeFrames )
    {
        SDL_Log("GliVK: GPU time of %ld frames: %.3f ms average, %.3f ms at most",
                gs_lGpuTimeFrames, gs_dGpuTimeSum / gs_lGpuTimeFrames, gs_dGpuTimeMax);
        gs_dGpuTimeSum = gs_dGpuTimeMax = 0.0;
        gs_lGpuTimeFrames = 0;
    }
}

static void fn_vBeginCommands(void)
{
    VkCommandBufferBeginInfo stBegin;

    gs_bShadows = 0;
    gs_lHwRays = 0;
    gs_bShadowMapOpen = 0;
    gs_bShadowCommandsOpen = 0;
    gs_lNbPointCasters = 0;
#if defined(WIDE_POINTERS)
    if ( gs_hHwShadowFragmentShader != VK_NULL_HANDLE && gs_a_stFrame[gs_lFrame].hHwSet != VK_NULL_HANDLE )
    {
        GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
        long bMade;
        VkAccelerationStructureKHR hScene = GLI_fn_hPrepareHwScene(gs_lFrame, &bMade);

        if ( hScene != VK_NULL_HANDLE && (bMade || hScene != p_stFrame->hScene) )
        {
            VkWriteDescriptorSetAccelerationStructureKHR stStructure;
            VkWriteDescriptorSet stWrite;

            memset(&stStructure, 0, sizeof(stStructure));
            stStructure.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
            stStructure.accelerationStructureCount = 1;
            stStructure.pAccelerationStructures = &hScene;
            memset(&stWrite, 0, sizeof(stWrite));
            stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            stWrite.pNext = &stStructure;
            stWrite.dstSet = p_stFrame->hHwSet;
            stWrite.dstBinding = 2;
            stWrite.descriptorCount = 1;
            stWrite.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
            M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        }
        p_stFrame->hScene = hScene;
        if ( hScene != VK_NULL_HANDLE && gs_bPixelLighting )
        {
            gs_lHwRays = (GLD_PC_lGetQuality(GLD_PC_C_lQualityShadows) == 1 ? C_lHwRayShadows : 0)
                         | (GLD_PC_lGetQuality(GLD_PC_C_lQualityAmbientOcclusion) == 1 ? C_lHwRayAmbient : 0)
                         | (GLD_PC_lGetQuality(GLD_PC_C_lQualityGlobalIllumination) == 1 ? C_lHwRayBounce : 0);
        }
        gs_bShadows = gs_lHwRays != 0;
    }
#endif /* WIDE_POINTERS */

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
        fn_vBeginRendering(0);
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

/* The tone map the engine asks for, where the device can draw it (0, 1), with the bloom
   (C_lToneMapBloom) */
static long fn_lGetToneMap(void)
{
    if ( gs_lToneMapLimit < 1 || GLD_PC_lGetQuality(GLD_PC_C_lQualityToneMap) != 1 )
    {
        return 0;
    }
    return (gs_lBloomLimit >= 1 && GLD_PC_lGetQuality(GLD_PC_C_lQualityBloom) == 1) ? (1 | C_lToneMapBloom) : 1;
}

static void fn_vDestroyTarget(void)
{
    if ( gs_hBloomTargetView != VK_NULL_HANDLE )
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hBloomTargetView, NULL);
    if ( gs_hBloomView != VK_NULL_HANDLE )
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hBloomView, NULL);
    if ( gs_hBloomImage != VK_NULL_HANDLE )
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hBloomImage, NULL);
    if ( gs_hBloomMemory != VK_NULL_HANDLE )
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hBloomMemory, NULL);
    gs_hBloomTargetView = gs_hBloomView = VK_NULL_HANDLE;
    gs_hBloomImage = VK_NULL_HANDLE;
    gs_hBloomMemory = VK_NULL_HANDLE;
    if ( gs_hOutputView != VK_NULL_HANDLE )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hOutputView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hOutputImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hOutputMemory, NULL);
    }
    gs_hOutputView = VK_NULL_HANDLE;
    gs_hOutputImage = VK_NULL_HANDLE;
    gs_hOutputMemory = VK_NULL_HANDLE;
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
    if ( gs_hTargetView != VK_NULL_HANDLE )
    {
        M_VK(DestroyImageView)(GLI_g_hVKDevice, gs_hTargetView, NULL);
        M_VK(DestroyImage)(GLI_g_hVKDevice, gs_hTargetImage, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, gs_hTargetMemory, NULL);
    }
    gs_hTargetView = VK_NULL_HANDLE;
    gs_hTargetImage = VK_NULL_HANDLE;
    gs_hTargetMemory = VK_NULL_HANDLE;
}

/* the bloom's image of half the picture's size with its mips, a view of them all and one of the
   first, its set (read by the tone map, clamped and filtered), its layout and pipelines (made
   once); 0 when one fails */
static long fn_bCreateBloom(void)
{
    VkFormat eFormat = C_eToneMapFormat;
    VkImageViewCreateInfo stView;
    VkDescriptorImageInfo stImage;
    VkWriteDescriptorSet stWrite;
    uint32_t ulSize;

    gs_stBloomExtent.width = (gs_stRenderExtent.width + 1) / 2;
    gs_stBloomExtent.height = (gs_stRenderExtent.height + 1) / 2;
    for ( gs_lNbBloomLevels = 1, ulSize = gs_stBloomExtent.width > gs_stBloomExtent.height ? gs_stBloomExtent.width
                                                                                           : gs_stBloomExtent.height ;
          gs_lNbBloomLevels < C_lNbBloomLevels && (ulSize >> gs_lNbBloomLevels) > 0 ; )
    {
        gs_lNbBloomLevels++;
    }
    if ( !fn_bCreateImage(eFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
                          | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                          VK_IMAGE_ASPECT_COLOR_BIT, (long)gs_stBloomExtent.width, (long)gs_stBloomExtent.height,
                          gs_lNbBloomLevels, 1, &gs_hBloomImage, &gs_hBloomMemory, &gs_hBloomView) )
    {
        return 0;
    }
    memset(&stView, 0, sizeof(stView));
    stView.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    stView.image = gs_hBloomImage;
    stView.viewType = VK_IMAGE_VIEW_TYPE_2D;
    stView.format = eFormat;
    stView.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stView.subresourceRange.levelCount = 1;
    stView.subresourceRange.layerCount = 1;
    if ( M_VK(CreateImageView)(GLI_g_hVKDevice, &stView, NULL, &gs_hBloomTargetView) != VK_SUCCESS )
    {
        gs_hBloomTargetView = VK_NULL_HANDLE;
        return 0;
    }
    if ( gs_hBloomSet == VK_NULL_HANDLE )
    {
        VkDescriptorSetAllocateInfo stAlloc;

        memset(&stAlloc, 0, sizeof(stAlloc));
        stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        stAlloc.descriptorPool = gs_hDescriptorPool;
        stAlloc.descriptorSetCount = 1;
        stAlloc.pSetLayouts = &gs_hSetLayout;
        if ( M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &gs_hBloomSet) != VK_SUCCESS )
        {
            gs_hBloomSet = VK_NULL_HANDLE;
            return 0;
        }
    }
    if ( gs_hBloomLayout == VK_NULL_HANDLE )
    {
        VkDescriptorSetLayout a_hSetLayout[2];
        VkPipelineLayoutCreateInfo stLayout;

        a_hSetLayout[0] = gs_hSetLayout;
        a_hSetLayout[1] = gs_hSetLayout;
        memset(&stLayout, 0, sizeof(stLayout));
        stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        stLayout.setLayoutCount = 2;
        stLayout.pSetLayouts = a_hSetLayout;
        if ( M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &gs_hBloomLayout) != VK_SUCCESS )
        {
            gs_hBloomLayout = VK_NULL_HANDLE;
            return 0;
        }
    }
    if ( gs_hBloomPipeline == VK_NULL_HANDLE )
    {
        gs_hBloomPipeline = fn_hCreatePassPipeline(gs_hBloomFragmentShader, &eFormat, gs_hBloomLayout);
    }
    if ( gs_hToneMapBloomPipeline == VK_NULL_HANDLE )
    {
        gs_hToneMapBloomPipeline = fn_hCreatePassPipeline(gs_hToneMapBloomFragmentShader, &gs_eColorFormat, gs_hBloomLayout);
    }
    if ( gs_hBloomPipeline == VK_NULL_HANDLE || gs_hToneMapBloomPipeline == VK_NULL_HANDLE )
    {
        return 0;
    }
    stImage.sampler = gs_a_hSampler[C_lAddressClampClamp];
    stImage.imageView = gs_hBloomView;
    stImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    memset(&stWrite, 0, sizeof(stWrite));
    stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    stWrite.dstSet = gs_hBloomSet;
    stWrite.descriptorCount = 1;
    stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    stWrite.pImageInfo = &stImage;
    M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
    return 1;
}

/* the colour target and the depth buffer at lScale % of the swapchain's extent, with lSamples
   samples a pixel, floating-point with the tone map (the device idle: they and the pipelines
   may be in use by the frames in flight) */
static long fn_bCreateTarget(long lScale, long lSamples, long lToneMap)
{
    uint32_t ulMax = GLI_g_stVKDeviceProperties.limits.maxImageDimension2D;
    VkFormat eTargetFormat = lToneMap ? C_eToneMapFormat : gs_eColorFormat;

    fn_vDestroyTarget();
    if ( lSamples != gs_lSamples || eTargetFormat != gs_eTargetFormat )
    {
        fn_vDestroyPipelines();
        gs_lSamples = lSamples;
        gs_eTargetFormat = eTargetFormat;
    }
    gs_lToneMap = lToneMap;
    gs_lRenderScale = lScale;
    gs_stRenderExtent.width = (uint32_t)(((uint64_t)gs_stExtent.width * (uint32_t)lScale + 50) / 100);
    gs_stRenderExtent.height = (uint32_t)(((uint64_t)gs_stExtent.height * (uint32_t)lScale + 50) / 100);
    if ( gs_stRenderExtent.width < 1 ) gs_stRenderExtent.width = 1;
    if ( gs_stRenderExtent.height < 1 ) gs_stRenderExtent.height = 1;
    if ( gs_stRenderExtent.width > ulMax ) gs_stRenderExtent.width = ulMax;
    if ( gs_stRenderExtent.height > ulMax ) gs_stRenderExtent.height = ulMax;
    if ( !fn_bCreateImage(gs_eTargetFormat,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
                          | (lToneMap ? VK_IMAGE_USAGE_SAMPLED_BIT : VK_IMAGE_USAGE_TRANSFER_SRC_BIT),
                          VK_IMAGE_ASPECT_COLOR_BIT, (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, 1,
                          &gs_hTargetImage, &gs_hTargetMemory, &gs_hTargetView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: colour target %ux%u failed", gs_stRenderExtent.width,
                     gs_stRenderExtent.height);
        return 0;
    }
    if ( !fn_bCreateImage(C_eDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                          (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, lSamples,
                          &gs_hDepthImage, &gs_hDepthMemory, &gs_hDepthView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: depth buffer failed");
        return 0;
    }
    if ( lSamples > 1
         && !fn_bCreateImage(gs_eTargetFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                             (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, lSamples,
                             &gs_hMultiImage, &gs_hMultiMemory, &gs_hMultiView) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %ld-sample image failed", lSamples);
        return 0;
    }
    if ( lToneMap )
    {
        VkDescriptorImageInfo stImage;
        VkWriteDescriptorSet stWrite;

        if ( !fn_bCreateImage(gs_eColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT, (long)gs_stRenderExtent.width, (long)gs_stRenderExtent.height, 1, 1,
                              &gs_hOutputImage, &gs_hOutputMemory, &gs_hOutputView) )
        {
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: tone map image failed");
            return 0;
        }
        if ( gs_hToneMapSet == VK_NULL_HANDLE )
        {
            VkDescriptorSetAllocateInfo stAlloc;

            memset(&stAlloc, 0, sizeof(stAlloc));
            stAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            stAlloc.descriptorPool = gs_hDescriptorPool;
            stAlloc.descriptorSetCount = 1;
            stAlloc.pSetLayouts = &gs_hSetLayout;
            if ( M_VK(AllocateDescriptorSets)(GLI_g_hVKDevice, &stAlloc, &gs_hToneMapSet) != VK_SUCCESS )
            {
                gs_hToneMapSet = VK_NULL_HANDLE;
                SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: tone map set failed");
                return 0;
            }
        }
        if ( gs_hToneMapPipeline == VK_NULL_HANDLE )
        {
            gs_hToneMapPipeline = fn_hCreatePassPipeline(gs_hToneMapFragmentShader, &gs_eColorFormat, gs_hPipelineLayout);
            if ( gs_hToneMapPipeline == VK_NULL_HANDLE )
            {
                return 0;
            }
        }
        stImage.sampler = gs_a_hSampler[0];
        stImage.imageView = gs_hTargetView;
        stImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        memset(&stWrite, 0, sizeof(stWrite));
        stWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        stWrite.dstSet = gs_hToneMapSet;
        stWrite.descriptorCount = 1;
        stWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        stWrite.pImageInfo = &stImage;
        M_VK(UpdateDescriptorSets)(GLI_g_hVKDevice, 1, &stWrite, 0, NULL);
        if ( (lToneMap & C_lToneMapBloom) && !fn_bCreateBloom() )
        {
            /* the tone map without it; not asked again */
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: the bloom failed: none");
            gs_lBloomLimit = 0;
            gs_lToneMap &= ~C_lToneMapBloom;
            GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityBloom, 0);
        }
    }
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
    }
    return fn_bCreateTarget(fn_lGetRenderScale(), fn_lGetSamples(), fn_lGetToneMap());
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

static long fn_bBeginFrame(void)
{
    GLI_tdstVKFrame *p_stFrame;
    VkResult eResult;
    long lTry;

    if ( gs_bFrameOpen )
    {
        return 1;
    }
    if ( GLI_g_hVKDevice == VK_NULL_HANDLE || gs_hPipelineLayout == VK_NULL_HANDLE )
    {
        return 0;
    }
    p_stFrame = &gs_a_stFrame[gs_lFrame];
    gs_bPixelLighting = GLD_PC_lGetQuality(GLD_PC_C_lQualityPixelLighting) == 1;
    /* the shadows are drawn by the per-pixel lights' rays: given again every frame, as the
       per-pixel lighting goes on and off */
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityShadows, ((gs_hHwShadowFragmentShader != VK_NULL_HANDLE && gs_bPixelLighting)
                                                || gs_hShadowMapPipeline != VK_NULL_HANDLE) ? 1 : 0);
    if ( gs_hSwapchain != VK_NULL_HANDLE && !gs_bSwapchainStale
         && (fn_lGetRenderScale() != gs_lRenderScale || fn_lGetSamples() != gs_lSamples
             || fn_lGetToneMap() != gs_lToneMap) )
    {
        M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
        if ( !fn_bCreateTarget(fn_lGetRenderScale(), fn_lGetSamples(), fn_lGetToneMap()) )
        {
            gs_bSwapchainStale = 1;
        }
    }
    for ( lTry = 0 ; lTry < 2 ; lTry++ )
    {
        if ( gs_hSwapchain == VK_NULL_HANDLE || gs_bSwapchainStale )
        {
            if ( !GLI_fn_bCreateSwapchain() )
            {
                return 0;
            }
        }
        M_VK(WaitForFences)(GLI_g_hVKDevice, 1, &p_stFrame->hFence, VK_TRUE, UINT64_MAX);
        eResult = M_VK(AcquireNextImageKHR)(GLI_g_hVKDevice, gs_hSwapchain, UINT64_MAX, p_stFrame->hAcquired,
                                            VK_NULL_HANDLE, &gs_ulImage);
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
    fn_vReadGpuTime(p_stFrame);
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
    if ( gs_bHitCheck && p_stFrame->p_ucHwData != NULL )
    {
        /* the frame's ray hits whose record holds this frame's near plane (GLI_HwElement.frag) */
        uint32_t *p_ulCount = (uint32_t *)p_stFrame->p_ucHwData;

        gs_a_ulHitCheck[0] += p_ulCount[8];
        gs_a_ulHitCheck[1] += p_ulCount[9];
        p_ulCount[8] = p_ulCount[9] = 0;
        if ( ++gs_lHitFrames == C_lGpuTimeFrames )
        {
            SDL_Log("GliVK: ray hits of %d frames: %llu checked, %llu found their record", C_lGpuTimeFrames,
                    gs_a_ulHitCheck[0], gs_a_ulHitCheck[1]);
            gs_a_ulHitCheck[0] = gs_a_ulHitCheck[1] = 0;
            gs_lHitFrames = 0;
        }
    }
    if ( gs_hHwShadowFragmentShader != VK_NULL_HANDLE && p_stFrame->p_ucHwData != NULL )
    {
        GLI_fn_vHwCountLightStops((uint32_t *)(p_stFrame->p_ucHwData + C_ulHwStopsOffset));
    }
    p_stFrame->ulHwUsed = C_ulHwCheckBytes + C_ulHwShadowViewBytes;
    gs_lAnisotropy = fn_lGetAnisotropy();
    gs_bFrameOpen = 1;
    gs_bAcquireWaited = 0;
    fn_vBeginCommands();
    fn_vImageBarrier(p_stFrame->hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    /* the target's last frame copied out (the copy is in the previous frame's submission), or
       read by the tone map pass */
    fn_vImageBarrier(p_stFrame->hCommands, gs_hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                     VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    if ( gs_hOutputImage != VK_NULL_HANDLE )
    {
        /* the tone map's image: its last frame copied out */
        fn_vImageBarrier(p_stFrame->hCommands, gs_hOutputImage, VK_IMAGE_ASPECT_COLOR_BIT,
                         VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                         VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0,
                         VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    if ( gs_hMultiImage != VK_NULL_HANDLE )
    {
        /* the multisampled image's last frame drawn */
        fn_vImageBarrier(p_stFrame->hCommands, gs_hMultiImage, VK_IMAGE_ASPECT_COLOR_BIT,
                         VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                         VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                         VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                         VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    fn_vImageBarrier(p_stFrame->hCommands, gs_hDepthImage, VK_IMAGE_ASPECT_DEPTH_BIT,
                     VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                     VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                     VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    fn_vBeginRendering(1);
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

/* a barrier on mips lFirst to lFirst + lCount - 1 of a colour image */
static void fn_vMipBarrier(VkCommandBuffer hCommands, VkImage hImage, long lFirst, long lCount,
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
    stBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stBarrier.subresourceRange.baseMipLevel = (uint32_t)lFirst;
    stBarrier.subresourceRange.levelCount = (uint32_t)lCount;
    stBarrier.subresourceRange.layerCount = 1;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    stInfo.imageMemoryBarrierCount = 1;
    stInfo.pImageMemoryBarriers = &stBarrier;
    M_VK(CmdPipelineBarrier2)(hCommands, &stInfo);
}

/* the bloom's image: what the target (shader-readable) drew above white into its first mip,
   each further mip blitted from the one before; left shader-readable for the tone map. Its
   last reads were the frames before's tone maps, on the same queue */
static void fn_vBloom(VkCommandBuffer hCommands)
{
    VkRenderingAttachmentInfo stColor;
    VkRenderingInfo stInfo;
    VkViewport stViewport;
    VkRect2D stScissor;
    long lLevel;

    fn_vMipBarrier(hCommands, gs_hBloomImage, 0, 1, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                   VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = gs_hBloomTargetView;
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = gs_stBloomExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    stViewport.x = 0.0f;
    stViewport.y = 0.0f;
    stViewport.width = (float)gs_stBloomExtent.width;
    stViewport.height = (float)gs_stBloomExtent.height;
    stViewport.minDepth = 0.0f;
    stViewport.maxDepth = 1.0f;
    stScissor.offset.x = 0;
    stScissor.offset.y = 0;
    stScissor.extent = gs_stBloomExtent;
    M_VK(CmdSetViewport)(hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
    M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hBloomPipeline);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hBloomLayout, 0, 1, &gs_hToneMapSet,
                                0, NULL);
    M_VK(CmdDraw)(hCommands, 3, 1, 0, 0);
    M_VK(CmdEndRendering)(hCommands);
    fn_vMipBarrier(hCommands, gs_hBloomImage, 0, 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    for ( lLevel = 1 ; lLevel < gs_lNbBloomLevels ; lLevel++ )
    {
        VkImageBlit stBlit;
        int32_t lW = (int32_t)(gs_stBloomExtent.width >> lLevel), lH = (int32_t)(gs_stBloomExtent.height >> lLevel);

        fn_vMipBarrier(hCommands, gs_hBloomImage, lLevel, 1, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                       VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        memset(&stBlit, 0, sizeof(stBlit));
        stBlit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        stBlit.srcSubresource.mipLevel = (uint32_t)(lLevel - 1);
        stBlit.srcSubresource.layerCount = 1;
        stBlit.dstSubresource = stBlit.srcSubresource;
        stBlit.dstSubresource.mipLevel = (uint32_t)lLevel;
        stBlit.srcOffsets[1].x = (int32_t)(gs_stBloomExtent.width >> (lLevel - 1));
        stBlit.srcOffsets[1].y = (int32_t)(gs_stBloomExtent.height >> (lLevel - 1));
        stBlit.srcOffsets[1].z = 1;
        stBlit.dstOffsets[1].x = lW > 0 ? lW : 1;
        stBlit.dstOffsets[1].y = lH > 0 ? lH : 1;
        stBlit.dstOffsets[1].z = 1;
        if ( stBlit.srcOffsets[1].x < 1 ) stBlit.srcOffsets[1].x = 1;
        if ( stBlit.srcOffsets[1].y < 1 ) stBlit.srcOffsets[1].y = 1;
        M_VK(CmdBlitImage)(hCommands, gs_hBloomImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           gs_hBloomImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &stBlit, VK_FILTER_LINEAR);
        fn_vMipBarrier(hCommands, gs_hBloomImage, lLevel, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    }
    fn_vMipBarrier(hCommands, gs_hBloomImage, 0, gs_lNbBloomLevels, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                   VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

/* the floating-point target drawn into the tone map's image (window's format, same size),
   with the bloom added where it is on */
static void fn_vToneMap(VkCommandBuffer hCommands)
{
    VkRenderingAttachmentInfo stColor;
    VkRenderingInfo stInfo;
    VkViewport stViewport;
    VkRect2D stScissor;

    fn_vImageBarrier(hCommands, gs_hTargetImage, VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    if ( gs_lToneMap & C_lToneMapBloom )
    {
        fn_vBloom(hCommands);
    }
    memset(&stColor, 0, sizeof(stColor));
    stColor.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stColor.imageView = gs_hOutputView;
    stColor.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    stColor.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    stColor.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent = gs_stRenderExtent;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 1;
    stInfo.pColorAttachments = &stColor;
    M_VK(CmdBeginRendering)(hCommands, &stInfo);
    stViewport.x = 0.0f;
    stViewport.y = 0.0f;
    stViewport.width = (float)gs_stRenderExtent.width;
    stViewport.height = (float)gs_stRenderExtent.height;
    stViewport.minDepth = 0.0f;
    stViewport.maxDepth = 1.0f;
    stScissor.offset.x = 0;
    stScissor.offset.y = 0;
    stScissor.extent = gs_stRenderExtent;
    M_VK(CmdSetViewport)(hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(hCommands, 0, 1, &stScissor);
    if ( gs_lToneMap & C_lToneMapBloom )
    {
        VkDescriptorSet a_hSet[2];

        a_hSet[0] = gs_hToneMapSet;
        a_hSet[1] = gs_hBloomSet;
        M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hToneMapBloomPipeline);
        M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hBloomLayout, 0, 2, a_hSet, 0, NULL);
    }
    else
    {
        M_VK(CmdBindPipeline)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hToneMapPipeline);
        M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hPipelineLayout, 0, 1, &gs_hToneMapSet,
                                    0, NULL);
    }
    M_VK(CmdDraw)(hCommands, 3, 1, 0, 0);
    M_VK(CmdEndRendering)(hCommands);
    gs_stBound.bValid = 0;
}

/* the frame's picture (the target, or the tone map's image) into the acquired swapchain image:
   at the same size an exact copy, else a blit with linear filtering */
static void fn_vCopyTarget(VkCommandBuffer hCommands)
{
    VkImage hSource = gs_lToneMap ? gs_hOutputImage : gs_hTargetImage;
    VkImageCopy stCopy;
    VkImageBlit stBlit;

    if ( gs_lToneMap )
    {
        fn_vToneMap(hCommands);
    }
    fn_vImageBarrier(hCommands, hSource, VK_IMAGE_ASPECT_COLOR_BIT,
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
        M_VK(CmdBlitImage)(hCommands, hSource, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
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
    M_VK(CmdCopyImage)(hCommands, hSource, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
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
    fn_vImageBarrier(hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    memset(&stRegion, 0, sizeof(stRegion));
    stRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    stRegion.imageSubresource.layerCount = 1;
    stRegion.imageExtent.width = gs_stExtent.width;
    stRegion.imageExtent.height = gs_stExtent.height;
    stRegion.imageExtent.depth = 1;
    M_VK(CmdCopyImageToBuffer)(hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               p_stPicture->hBuffer, 1, &stRegion);
    fn_vImageBarrier(hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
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
    fn_vEndRendering();
    fn_vCopyTarget(p_stFrame->hCommands);
    fn_vRecordPicture(p_stFrame->hCommands, &stPicture);
    fn_vImageBarrier(p_stFrame->hCommands, gs_a_hImage[gs_ulImage], VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_NONE, 0);
    fn_vSubmit(1);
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

    if ( ulCount == 0 || !fn_bBeginFrame() )
    {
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

void __cdecl GLI_fn_vHwTextureMean(float *a4_xMean)
{
    static const float a4_xWhite[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

    memcpy(a4_xMean, gs_p_stTexture != NULL ? gs_p_stTexture->a4_xMean : a4_xWhite, 4 * sizeof(float));
}

long __cdecl GLI_fn_lHwRays(void)
{
    return gs_lHwRays;
}

long __cdecl GLI_fn_bHwStatesOpaque(void)
{
    return !gs_a_ulRenderState[GLI_D3DRS_ALPHABLENDENABLE] && !gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE]
           && !gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE];
}

long __cdecl GLI_VK_fn_bDrawHwElement(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkDeviceSize ulIndexOffset,
                                   VkBuffer hEndBuffer, VkDeviceSize ulEndVertexOffset,
                                   uint32_t ulNbIndices, uint32_t ulDataOffset, long lCull, const float *a4_xClipWindow)
{
    GLI_tdstVKFrame *p_stFrame = &gs_a_stFrame[gs_lFrame];
    VkCommandBuffer hCommands = p_stFrame->hCommands;
    VkBuffer a_hBuffer[2];
    VkDeviceSize a_ulOffset[2];
    unsigned long ulKey = gs_bPixelLighting ? (C_ulKeyHw | C_ulKeyHwPixel) : C_ulKeyHw;
    VkRect2D stScissor;
    long lLeft, lRight, lTop, lBottom;
    float xScaleX, xScaleY;

    if ( !gs_bFrameOpen || !gs_bRendering )
    {
        return 0;
    }
    if ( gs_bShadows )
    {
        ulKey |= C_ulKeyHwShadow;
    }
    else if ( gs_bShadowMapLaidOut && gs_a16_xShadow[15] != 0.0f )
    {
        ulKey |= C_ulKeyHwMap;      /* the drawn actors' shadow map, read even before its casters are drawn */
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
    fn_vApplyStates(GLI_D3DPT_TRIANGLELIST, ulKey);
    M_VK(CmdBindDescriptorSets)(hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, gs_hPipelineLayout, 1, 1,
                                &p_stFrame->hHwSet, 1, &ulDataOffset);

    /* the clip window: the PC branch clips the triangles to its edges, which the vertex shaders
       put at (edge + 0.5) * scale on the target; the pixels drawn of the clipped triangle are those
       whose centre lies on or right of (below) the first edge and left of (above) the second */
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
        return 1;
    }
    stScissor.offset.x = (int32_t)lLeft;
    stScissor.offset.y = (int32_t)lTop;
    stScissor.extent.width = (uint32_t)(lRight - lLeft);
    stScissor.extent.height = (uint32_t)(lBottom - lTop);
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
    fn_vImageBarrier(hCommands, gs_stBitmap.hImage, VK_IMAGE_ASPECT_COLOR_BIT,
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
    fn_vImageBarrier(hCommands, gs_stBitmap.hImage, VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    fn_vBeginRendering(0);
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
