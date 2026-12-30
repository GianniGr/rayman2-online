/*
 ----------------------------------------------------------------------------------------
  GliVKvf.h : the Vulkan 1.3 renderer driver.

  Linked into the exe, in the OpenGL driver's form; its entry points are in the table
  GLI_g_stDriverVK (GLI/Specif/GLI_Drivers.h). GliShared/ has what the drivers share (clip
  pipeline, render states, texture formats and costs, common functions and data); this folder
  is the device layer: device creation and reset, flips, clears, texture download and the
  device calls of GliDX6vf_State.h (GLI_DRV_M_*).
  The window comes from SDL (GAM/sdl_main.c), its surface and the Vulkan functions too
  (SDL_Vulkan_*: no loader library).
 ----------------------------------------------------------------------------------------
 */
#ifndef GLIVKVF_H
#define GLIVKVF_H

#include <stddef.h>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GLI/Specif/PC_DevInfo.h"
#include "GLI/hwdrv_st.h"
#include "GLI/Init_Gli.h"
#include "GLI/GLD.h"
#include "GLI/Texture.h"
#include "GLI/Specif/PC_Texture.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLD/Specif/DevVpt.h"

/* ---- Vulkan functions --------------------------------------------------------------- */
/* The functions the driver calls, looked up from SDL's vkGetInstanceProcAddr (instance level)
   and vkGetDeviceProcAddr (device level). One list per level, expanded into the table and
   its lookups. */
#define GLI_M_VKGLOBALFUNCTIONS                         \
    GLI_M_VKF(CreateInstance)                           \
    GLI_M_VKF(EnumerateInstanceVersion)

#define GLI_M_VKINSTANCEFUNCTIONS                       \
    GLI_M_VKF(DestroyInstance)                          \
    GLI_M_VKF(EnumeratePhysicalDevices)                 \
    GLI_M_VKF(GetPhysicalDeviceProperties)              \
    GLI_M_VKF(GetPhysicalDeviceFeatures2)               \
    GLI_M_VKF(GetPhysicalDeviceQueueFamilyProperties)   \
    GLI_M_VKF(GetPhysicalDeviceMemoryProperties)        \
    GLI_M_VKF(GetPhysicalDeviceFormatProperties)        \
    GLI_M_VKF(GetPhysicalDeviceSurfaceSupportKHR)       \
    GLI_M_VKF(GetPhysicalDeviceSurfaceCapabilitiesKHR)  \
    GLI_M_VKF(GetPhysicalDeviceSurfaceFormatsKHR)       \
    GLI_M_VKF(GetPhysicalDeviceSurfacePresentModesKHR)  \
    GLI_M_VKF(EnumerateDeviceExtensionProperties)       \
    GLI_M_VKF(CreateDevice)                             \
    GLI_M_VKF(GetDeviceProcAddr)

#define GLI_M_VKDEVICEFUNCTIONS                         \
    GLI_M_VKF(DestroyDevice)                            \
    GLI_M_VKF(GetDeviceQueue)                           \
    GLI_M_VKF(DeviceWaitIdle)                           \
    GLI_M_VKF(CreateSwapchainKHR)                       \
    GLI_M_VKF(DestroySwapchainKHR)                      \
    GLI_M_VKF(GetSwapchainImagesKHR)                    \
    GLI_M_VKF(AcquireNextImageKHR)                      \
    GLI_M_VKF(QueuePresentKHR)                          \
    GLI_M_VKF(QueueSubmit2)                             \
    GLI_M_VKF(CreateImage)                              \
    GLI_M_VKF(DestroyImage)                             \
    GLI_M_VKF(CreateImageView)                          \
    GLI_M_VKF(DestroyImageView)                         \
    GLI_M_VKF(GetImageMemoryRequirements)               \
    GLI_M_VKF(BindImageMemory)                          \
    GLI_M_VKF(CreateBuffer)                             \
    GLI_M_VKF(DestroyBuffer)                            \
    GLI_M_VKF(GetBufferMemoryRequirements)              \
    GLI_M_VKF(BindBufferMemory)                         \
    GLI_M_VKF(AllocateMemory)                           \
    GLI_M_VKF(FreeMemory)                               \
    GLI_M_VKF(MapMemory)                                \
    GLI_M_VKF(CreateCommandPool)                        \
    GLI_M_VKF(DestroyCommandPool)                       \
    GLI_M_VKF(AllocateCommandBuffers)                   \
    GLI_M_VKF(BeginCommandBuffer)                       \
    GLI_M_VKF(EndCommandBuffer)                         \
    GLI_M_VKF(ResetCommandBuffer)                       \
    GLI_M_VKF(CreateFence)                              \
    GLI_M_VKF(DestroyFence)                             \
    GLI_M_VKF(WaitForFences)                            \
    GLI_M_VKF(ResetFences)                              \
    GLI_M_VKF(CreateSemaphore)                          \
    GLI_M_VKF(DestroySemaphore)                         \
    GLI_M_VKF(CreateSampler)                            \
    GLI_M_VKF(DestroySampler)                           \
    GLI_M_VKF(CreateDescriptorSetLayout)                \
    GLI_M_VKF(DestroyDescriptorSetLayout)               \
    GLI_M_VKF(CreateDescriptorPool)                     \
    GLI_M_VKF(DestroyDescriptorPool)                    \
    GLI_M_VKF(AllocateDescriptorSets)                   \
    GLI_M_VKF(FreeDescriptorSets)                       \
    GLI_M_VKF(UpdateDescriptorSets)                     \
    GLI_M_VKF(CreatePipelineLayout)                     \
    GLI_M_VKF(DestroyPipelineLayout)                    \
    GLI_M_VKF(CreateShaderModule)                       \
    GLI_M_VKF(DestroyShaderModule)                      \
    GLI_M_VKF(CreateGraphicsPipelines)                  \
    GLI_M_VKF(DestroyPipeline)                          \
    GLI_M_VKF(CmdBeginRendering)                        \
    GLI_M_VKF(CmdEndRendering)                          \
    GLI_M_VKF(CmdPipelineBarrier2)                      \
    GLI_M_VKF(CmdBindPipeline)                          \
    GLI_M_VKF(CmdBindDescriptorSets)                    \
    GLI_M_VKF(CmdBindVertexBuffers)                     \
    GLI_M_VKF(CmdPushConstants)                         \
    GLI_M_VKF(CmdSetViewport)                           \
    GLI_M_VKF(CmdSetScissor)                            \
    GLI_M_VKF(CmdSetCullMode)                           \
    GLI_M_VKF(CmdSetDepthTestEnable)                    \
    GLI_M_VKF(CmdSetDepthWriteEnable)                   \
    GLI_M_VKF(CmdSetDepthCompareOp)                     \
    GLI_M_VKF(CmdDraw)                                  \
    GLI_M_VKF(CmdDrawIndexed)                           \
    GLI_M_VKF(CmdBindIndexBuffer)                       \
    GLI_M_VKF(CmdClearAttachments)                      \
    GLI_M_VKF(CmdCopyBufferToImage)                     \
    GLI_M_VKF(CmdCopyImage)                             \
    GLI_M_VKF(CmdCopyImageToBuffer)                     \
    GLI_M_VKF(CmdBlitImage)                             \
    GLI_M_VKF(CmdCopyBuffer)                            \
    GLI_M_VKF(CreateQueryPool)                          \
    GLI_M_VKF(DestroyQueryPool)                         \
    GLI_M_VKF(GetQueryPoolResults)                      \
    GLI_M_VKF(CmdResetQueryPool)                        \
    GLI_M_VKF(CmdWriteTimestamp2)

#define GLI_M_VKF(Name) PFN_vk##Name p_fn_##Name;
typedef struct GLI_tdstVKFunctions_
{
    PFN_vkGetInstanceProcAddr p_fn_GetInstanceProcAddr;
    GLI_M_VKGLOBALFUNCTIONS
    GLI_M_VKINSTANCEFUNCTIONS
    GLI_M_VKDEVICEFUNCTIONS
    PFN_vkWaitForPresentKHR p_fn_WaitForPresentKHR;    /* NULL: the device has no VK_KHR_present_wait */
} GLI_tdstVKFunctions;
#undef GLI_M_VKF

extern GLI_tdstVKFunctions GLI_g_stVK;

#define M_VK(Name)  (GLI_g_stVK.p_fn_##Name)

/* ---- A texture as the driver keeps it (the engine's texture holds a pointer to it where
   the Direct3D 6 driver keeps its texture interface, offset 0x10) ------------------------ */
#define C_lVKNbAddressModes     4       /* U wrap / clamp x V wrap / clamp */
/* the texture filter's anisotropy: 1 (the original's), 2, 4, 8, 16 (the engine's quality
   setting GLD_PC_C_lQualityAnisotropy, Rayman2.exe GLI/GLD.h) */
#define C_lVKNbAnisotropies     5
#define C_lVKNbSamplers         (C_lVKNbAddressModes * C_lVKNbAnisotropies)

/* what it shows, for GliModern/ */
#define C_lVKSurfaceOther       0
#define C_lVKSurfaceGlows       1       /* triangles with it give light: a beam, a flame */
#define C_lVKSurfaceMetal       2
#define C_lVKSurfaceWet         3       /* wet stone, ice, running water */
#define C_lVKSurfaceWater       4       /* water that stands or flows along */

typedef struct GLI_tdstVKTexture_
{
    VkImage         hImage;
    VkDeviceMemory  hMemory;
    VkImageView     hView;
    VkDescriptorSet a_hSet[C_lVKNbSamplers];       /* per sampler, made on first use */
    long            lWidth, lHeight;
    long            bAlphaFormat;       /* the pixel format the engine chose has alpha bits */
    long            bColorKey;          /* key pixels carry alpha 0 (colour key, format without alpha) */
    long            bMipMaps;           /* mip levels uploaded */
    long            lSlot;              /* its place among the textures (GliModern/'s array), -1: none */
    float           a3_xMean[3];        /* the mean of its colours times their alpha, 0 to 1 (GliModern/: what a glowing one lights) */
    long            lSurface;           /* C_lVKSurface* */
    unsigned long   ulSerial;           /* another one for each image made, 0: none (a handle may come back) */
} GLI_tdstVKTexture;

/* ---- Device (vk_dev.c) ------------------------------------------------------------- */
extern void            *GLI_VK_g_p_stSDLWindow;    /* the SDL window the swapchain presents to */
extern VkInstance       GLI_g_hVKInstance;
extern VkPhysicalDevice GLI_g_hVKPhysicalDevice;
extern VkDevice         GLI_g_hVKDevice;
extern VkQueue          GLI_g_hVKQueue;
extern VkSurfaceKHR     GLI_g_hVKSurface;       /* of the SDL window */
extern unsigned long    GLI_g_ulVKQueueFamily;
extern VkPhysicalDeviceProperties GLI_g_stVKDeviceProperties;
extern long             GLI_g_lVKNbAnisotropies; /* anisotropies the device filters with (1: none) */
extern char             GLI_g_szVKDeviceName[256]; /* ubi.ini GLI_Device (GLI_VK_DRV_fnl_EnumModes) */

long __cdecl GLI_fn_bLoadVKInstance(void);
long __cdecl GLI_fn_bHasUsableVKDevice(void);
long __cdecl GLI_fn_bCreateVKDevice(HWND hWnd);
void __cdecl GLI_fn_vDestroyVKDevice(void);
long __cdecl GLI_fn_lFindVKMemoryType(unsigned long ulTypeBits, VkMemoryPropertyFlags ulFlags);
long __cdecl GLI_fn_bCreateVKBuffer(VkDeviceSize ulSize, VkBufferUsageFlags ulUsage, VkBuffer *p_hBuffer,
                                    VkDeviceMemory *p_hMemory, void **p_p_vMapped);
void __cdecl GLI_VK_fn_vSwapBuffers(long bSynchro);

/* ---- Rendering (vk_draw.c) --------------------------------------------------------- */
long __cdecl GLI_VK_fn_bInitRenderer(void);
void __cdecl GLI_VK_fn_vCloseRenderer(void);
long __cdecl GLI_fn_bCreateSwapchain(void);
void __cdecl GLI_VK_fn_vResetRenderStates(void);
void __cdecl GLI_VK_fn_vSetViewport(long lScreenWidth, long lScreenHeight);
/* p_fn_vDraw's one draw (GLI_DrawBlackPolygons) kept until the frame's rendering starts */
void __cdecl GLI_VK_fn_vKeepBars(void (*p_fn_vDraw)(void));
void __cdecl GLI_VK_fn_vClearBuffers(long bZBuffer, long bColor, unsigned long ulColor);
void __cdecl GLI_VK_fn_vDrawBitmap(const unsigned int *p_ulRGBA, long lWidth, long lHeight,
                                long lLeft, long lTop, long lRight, long lBottom);
/* the bitmap last drawn by GLI_VK_fn_vDrawBitmap drawn again with some of its rows replaced */
long __cdecl GLI_VK_fn_bDrawBitmapRows(const unsigned int *p_ulRows, long lWidth, long lHeight,
                                    long lFirstRow, long lNbRows,
                                    long lLeft, long lTop, long lRight, long lBottom);
/* the frame recorded so far, to the GPU and finished, the frame staying open (before the
   textures it draws with are freed) */
void __cdecl GLI_fn_vFinishRecordedWork(void);
/* the frame presented (synchro: 1 vertical blank, -1 adaptive, 0 none) */
void __cdecl GLI_fn_vPresentFrame(int iInterval, long bLowLatency);
/* the descriptor set of a texture's view with the sampler of an address mode */
VkDescriptorSet __cdecl GLI_fn_hGetTextureSet(GLI_tdstVKTexture *p_stTexture, long lAddressMode);
void __cdecl GLI_fn_vFreeTextureSets(GLI_tdstVKTexture *p_stTexture);
/* an image and its view, RGBA8, sampled, filled by copies */
long __cdecl GLI_fn_bCreateTextureImage(GLI_tdstVKTexture *p_stTexture, long lWidth, long lHeight, long lLevels);
void __cdecl GLI_fn_vDestroyTextureImage(GLI_tdstVKTexture *p_stTexture);

/* ---- The modern renderer's hand-over (GliModern/, vk_draw.c) ------------------------ */
/* the driver's frame as the picture drawn into it needs it */
typedef struct GLI_tdstVKHandOver_
{
    VkCommandBuffer       hCommands;
    VkExtent2D            stExtent;       /* of the target, at the render scale */
    VkRect2D              stClipWindow;   /* the world's part of it */
    VkViewport            stViewport;     /* the driver's (half a pixel, the render scale) */
    float                 xScreenWidth, xScreenHeight;    /* the pixels the engine projects to */
    VkImage               hTargetImage;   /* the target without samples, a colour attachment, copied from; drawn so far where bClear is 0 */
    VkImageView           hColorView;     /* the target, multisampled where eSamples says so; a colour attachment */
    long                  lFrame;         /* the frame in flight, below C_lVKNbFrames */
    long                  lFirstSampler;  /* this frame's samplers: C_lVKNbAddressModes from here (GLI_fn_hGetVKSampler) */
    VkFormat              eColorFormat, eDepthFormat;
    VkSampleCountFlagBits eSamples;
    long                  bClear;         /* nothing drawn yet: the whole target is to be cleared to a4_xClearColor */
    float                 a4_xClearColor[4];
} GLI_tdstVKHandOver;
extern long GLI_g_bVKModern;                        /* the device has what the modern renderer needs (vk_dev.c) */
extern void (*GLI_g_p_fn_vVKModernClose)(void);     /* called before the device closes, idle; NULL: nothing to drop */
extern long GLI_g_bVKWithheld;
/* the engine's draws taken and left out, until 0 or the next present */
void __cdecl GLI_VK_fn_vWithholdDraws(long bWithhold);
/* p_fn_bDraw draws the world into the frame's target inside the clip window (left, right, top, bottom
   in the screen's pixels), outside the driver's rendering, which goes on after it.
   Returns 0 when it left the target as it was */
void __cdecl GLI_VK_fn_vHandOver(const float *a4_xClipWindow, long (*p_fn_bDraw)(const GLI_tdstVKHandOver *p_stFrame));
/* what is known of the frame before it opens (size, formats, samples), to make things for it early; 0: nothing yet */
long __cdecl GLI_VK_fn_bGetTarget(GLI_tdstVKHandOver *p_stFrame);

#define C_lVKNbTextureSlots     1026    /* the engine's 0x400, the white and the bitmap textures */
VkSampler __cdecl GLI_fn_hGetVKSampler(long lSampler);
long __cdecl GLI_fn_bCreateVKImage(VkFormat eFormat, VkImageUsageFlags ulUsage, VkImageAspectFlags ulAspect,
                                   long lWidth, long lHeight, long lNbLevels, long lNbSamples,
                                   VkImage *p_hImage, VkDeviceMemory *p_hMemory, VkImageView *p_hView);
void __cdecl GLI_fn_vVKImageBarrier(VkCommandBuffer hCommands, VkImage hImage, VkImageAspectFlags ulAspect,
                                    VkImageLayout eOld, VkImageLayout eNew,
                                    VkPipelineStageFlags2 ulSrcStage, VkAccessFlags2 ulSrcAccess,
                                    VkPipelineStageFlags2 ulDstStage, VkAccessFlags2 ulDstAccess);
/* where a resident element's vertices and indices (16 bits) are; 0: it is none */
typedef struct GLI_tdstVKElement_
{
    VkBuffer        hBuffer;
    VkDeviceSize    ulVertexOffset, ulIndexOffset;
    uint32_t        ulNbVertices, ulNbIndices;
} GLI_tdstVKElement;
long __cdecl GLI_VK_fn_bGetElement(GLI_tdxHandleToHwElement hElement, GLI_tdstVKElement *p_stPlace);

/* ---- Textures (vk_tex.c) ----------------------------------------------------------- */
/* Uploads: a texture's levels go through a staging buffer, copied by one command buffer that
   is sent when the staging buffer is full and at GLI_fn_vFlushTextureUploads, and waited for
   only before the next copies are recorded.
   Begin, then each level (the texels written where it points: lWidth x lHeight RGBA8), then
   end; the texture is sampled only after the flush. */
long __cdecl GLI_fn_bBeginTextureUpload(GLI_tdstVKTexture *p_stTexture, long lNbLevels);
void * __cdecl GLI_fn_p_vTextureUploadLevel(GLI_tdstVKTexture *p_stTexture, long lLevel, long lWidth, long lHeight);
void __cdecl GLI_fn_vEndTextureUpload(GLI_tdstVKTexture *p_stTexture, long lNbLevels);
void __cdecl GLI_fn_vFlushTextureUploads(void);
void __cdecl GLI_fn_vCloseTextureUploads(void);
/* A buffer range filled through the same staging buffer: the bytes written where it points
   (NULL: no room); used by vertex and index reads after the flush */
void * __cdecl GLI_fn_p_vBufferUpload(VkBuffer hBuffer, VkDeviceSize ulOffset, VkDeviceSize ulBytes);

/* ---- Hardware branch (vk_hw.c) ----------------------------------------------------- */
/* the resident elements' summary to the log when elements were made since the last one */
void __cdecl GLI_VK_fn_vReportHwElements(void);
unsigned char *__cdecl GLI_fn_p_ucAllocHwData(VkDeviceSize ulBytes, uint32_t *p_ulOffset);
/* hEndBuffer, ulEndVertexOffset: a morph's end element (VK_NULL_HANDLE: not a morph), its ratio
   in the draw data (GLI_VK_DRV_xSendElementMorphTriangles) */
long __cdecl GLI_VK_fn_bDrawHwElement(VkBuffer hBuffer, VkDeviceSize ulVertexOffset, VkDeviceSize ulIndexOffset,
                                   VkBuffer hEndBuffer, VkDeviceSize ulEndVertexOffset, uint32_t ulNbIndices, uint32_t ulDataOffset, long lCull, const float *a4_xClipWindow);
/* a resident element's vertex: GLI_C_ulHwVertexBytes (GliDX6vf/GLI_HwShared.h) */
extern long GLI_g_bVKClipDistance;
extern long GLI_g_bVKVertexStores;
/* the lighting check's counts (R2_VK_LIGHTCHECK) to the log since the last report */
void __cdecl GLI_fn_vReportHwCheck(void);
/* every resident element's memory freed (the device closes) */
void __cdecl GLI_VK_fn_vCloseHwElements(void);
/* frames in flight (vk_draw.c) */
#define C_lVKNbFrames           2

/* ---- Entry points (GLI_g_stDriverVK, vk_drv.c) and what the shared files call ---- */
void __cdecl GLI_VK_DRV_xInitDriver(void *hWnd, unsigned long ulWidth, unsigned long ulHeight, unsigned long ulBpp);
long __cdecl GLI_VK_DRV_fnl_EnumModes(char *szDriverName, char *szDeviceName);
int __cdecl GLI_VK_DRV_bLockDevice(void **pp_vVirtualScreen, long *p_lPitch);
int __cdecl GLI_VK_DRV_bUnlockDevice(void);
void __cdecl GLI_VK_DRV_vPrepareForGliFullScreen(void *hWnd);
int __cdecl GLI_VK_DRV_bBeginScene(void);
int __cdecl GLI_VK_DRV_bEndScene(void);
void __cdecl GLI_VK_DRV_vFlipDevice(void);
void __cdecl GLI_VK_DRV_vFlipDeviceWithSyncro(void);
void __cdecl GLI_VK_DRV_vClearDevice(int bZBuffer, int bColorBuffer, unsigned long ulColor);
void __cdecl GLI_VK_DRV_vWrite16bBitmapToBackBuffer(void *p_vSourceBuffer, long lWidth, long lHeight, long lLeft, long lTop, long lRight, long lBottom);
void __cdecl GLI_VK_DRV_vDownLoadTextures(long bRestore, long lTextureMode, int bReloading);
void __cdecl GLI_VK_DRV_vUnLoadTextures(void);
GLI_tdxHandleToHwElement __cdecl GLI_VK_DRV_xLoadElementIndexedTriangles(const GLI_tdstHwElementDesc *p_stElement);
void __cdecl GLI_VK_DRV_vFreeElement(GLI_tdxHandleToHwElement hElement);
void __cdecl GLI_VK_DRV_vSetMaterial(long lIndex, const GLI_tdstHwMaterial *p_stMaterial);
void __cdecl GLI_VK_DRV_vFreeMaterials(void);
void __cdecl GLI_VK_DRV_vSetCamera(const GLI_tdstHwCamera *p_stCamera);
void __cdecl GLI_VK_DRV_vSetLights(long lNbLights, const GLI_tdstHwLight *d_stLight);
void __cdecl GLI_VK_DRV_vSetObjectMatrix(const GLI_tdstHwObject *p_stObject);
void __cdecl GLI_VK_DRV_vSetObjectLights(long lNbLights, const GLI_tdstHwObjectLight *d_stLight);
long __cdecl GLI_VK_DRV_xSendElementIndexedTriangles(GLI_tdxHandleToHwElement hElement, long lMaterial, const GLI_tdstHwDraw *p_stDraw);
long __cdecl GLI_VK_DRV_xSendElementMorphTriangles(GLI_tdxHandleToHwElement hStart, GLI_tdxHandleToHwElement hEnd,
                                                    float xRatio, long lMaterial, const GLI_tdstHwDraw *p_stDraw);
int __cdecl GLI_VK_CreateOrResetDevice(HWND hwnd, LONG width, LONG height, LONG bpp);
int __cdecl GLI_VK_ReleaseDeviceObjects(int releaseDirectDraw);
void __cdecl GLI_VK_fn_vSetRenderState(DWORD ulState, DWORD ulValue);
void __cdecl GLI_VK_fn_vSetTextureStageState(DWORD ulStage, DWORD ulType, DWORD ulValue);
void __cdecl GLI_VK_fn_vSetTexture(DWORD ulStage, void *p_vTexture);
void __cdecl GLI_VK_fn_vDrawPrimitive(DWORD ulType, DWORD ulVertexType, void *p_vVertices, DWORD ulCount, DWORD ulFlags);

#endif /* GLIVKVF_H */
