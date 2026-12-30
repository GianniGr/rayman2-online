/*
 ----------------------------------------------------------------------------------------
  vk_dev.c : device of the Vulkan driver.

  The device layer the shared Direct3D 6 driver files call (GLI_VK_CreateOrResetDevice,
  GLI_VK_ReleaseDeviceObjects: used by GLI_DRV_vActivateGli, GLI_DRV_vCloseDriver) and the
  device entry points of that driver, each with the Direct3D 6 driver's behaviour, as the
  OpenGL driver gives them (ogl_dev.c):
    - fullscreen: SDL's fullscreen mode of the window, the swapchain made again at its size;
    - flips: a present of the swapchain; synchronised flips wait for the vertical blank
      (FIFO present) and for the extra frames the engine asks for;
    - surfaces are never lost: the restore path only reloads the textures.

  The Vulkan instance is made once (SDL's loader, SDL_Vulkan_GetInstanceExtensions); the
  device on the engine's window at GLI_VK_DRV_xInitDriver, kept until GLI_DRV_vCloseDriver.
  Device choice: the Vulkan devices that have Vulkan 1.3 (dynamic rendering, synchronization2),
  a graphics queue that presents to the window and swapchains; the one ubi.ini GLI_Device
  names, else the first discrete one, else the first.
 ----------------------------------------------------------------------------------------
 */
#include "GAM/GAM_system.h"
#include "GliVKvf/GliVKvf.h"
#include "PRF.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <stdlib.h>
#include <string.h>

#define C_hrFail            ((int)0x80004005)
#define C_lMaxVKDevices     8

GLI_tdstVKFunctions GLI_g_stVK;

void            *GLI_VK_g_p_stSDLWindow = NULL;
VkInstance       GLI_g_hVKInstance = VK_NULL_HANDLE;
VkPhysicalDevice GLI_g_hVKPhysicalDevice = VK_NULL_HANDLE;
VkDevice         GLI_g_hVKDevice = VK_NULL_HANDLE;
VkQueue          GLI_g_hVKQueue = VK_NULL_HANDLE;
VkSurfaceKHR     GLI_g_hVKSurface = VK_NULL_HANDLE;
unsigned long    GLI_g_ulVKQueueFamily = 0;
VkPhysicalDeviceProperties GLI_g_stVKDeviceProperties;
long GLI_g_lVKNbAnisotropies = 1;
long GLI_g_bVKVertexStores = 0;   /* the device's vertex shaders may write storage (the lighting check) */
long GLI_g_bVKClipDistance = 0;    /* the device has clip distances (vk_hw.c) */
long GLI_g_bVKModern = 0;          /* the device has what the modern renderer needs */
char             GLI_g_szVKDeviceName[256];

static long gs_bInstanceTried = 0;      /* the instance is made once, or never */
static VkPhysicalDeviceMemoryProperties gs_stMemory;

/*
 ----------------------------------------------------------------------------------------
  Description : the Vulkan instance (1.3), with the window surface extensions SDL names;
                the functions of GLI_M_VKGLOBALFUNCTIONS and GLI_M_VKINSTANCEFUNCTIONS
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_fn_bLoadVKInstance(void)
{
    VkApplicationInfo stApp;
    VkInstanceCreateInfo stInfo;
    char const *const *d_szExtensions;
    Uint32 ulNbExtensions = 0;
    uint32_t ulVersion = 0;
    long bOk = 1;

    if ( gs_bInstanceTried )
    {
        return GLI_g_hVKInstance != VK_NULL_HANDLE;
    }
    gs_bInstanceTried = 1;
    if ( !SDL_Vulkan_LoadLibrary(NULL) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        return 0;
    }
    GLI_g_stVK.p_fn_GetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    if ( GLI_g_stVK.p_fn_GetInstanceProcAddr == NULL )
    {
        return 0;
    }
#define GLI_M_VKF(Name)                                                                     \
    GLI_g_stVK.p_fn_##Name = (PFN_vk##Name)GLI_g_stVK.p_fn_GetInstanceProcAddr(NULL, "vk" #Name); \
    if ( GLI_g_stVK.p_fn_##Name == NULL ) { bOk = 0; }
    GLI_M_VKGLOBALFUNCTIONS
#undef GLI_M_VKF
    if ( !bOk || M_VK(EnumerateInstanceVersion)(&ulVersion) != VK_SUCCESS || ulVersion < VK_API_VERSION_1_3 )
    {
        SDL_SetError("no Vulkan 1.3");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        return 0;
    }

    d_szExtensions = SDL_Vulkan_GetInstanceExtensions(&ulNbExtensions);
    memset(&stApp, 0, sizeof(stApp));
    stApp.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    stApp.pApplicationName = "Rayman 2";
    stApp.pEngineName = "GliVK";
    stApp.apiVersion = VK_API_VERSION_1_3;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    stInfo.pApplicationInfo = &stApp;
    stInfo.enabledExtensionCount = ulNbExtensions;
    stInfo.ppEnabledExtensionNames = d_szExtensions;
    if ( M_VK(CreateInstance)(&stInfo, NULL, &GLI_g_hVKInstance) != VK_SUCCESS )
    {
        SDL_SetError("vkCreateInstance failed");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        GLI_g_hVKInstance = VK_NULL_HANDLE;
        return 0;
    }
#define GLI_M_VKF(Name)                                                                     \
    GLI_g_stVK.p_fn_##Name = (PFN_vk##Name)GLI_g_stVK.p_fn_GetInstanceProcAddr(GLI_g_hVKInstance, "vk" #Name); \
    if ( GLI_g_stVK.p_fn_##Name == NULL ) { bOk = 0; }
    GLI_M_VKINSTANCEFUNCTIONS
#undef GLI_M_VKF
    if ( !bOk )
    {
        SDL_SetError("Vulkan instance functions missing");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        return 0;
    }
    return 1;
}

/* a graphics queue family of the device (one that presents to the surface, when given);
   -1 when it has none */
static long fn_lFindQueueFamily(VkPhysicalDevice hDevice, VkSurfaceKHR hSurface)
{
    VkQueueFamilyProperties a_stFamily[16];
    uint32_t ulNbFamilies = 16, i;

    M_VK(GetPhysicalDeviceQueueFamilyProperties)(hDevice, &ulNbFamilies, NULL);
    if ( ulNbFamilies > 16 )
    {
        ulNbFamilies = 16;
    }
    M_VK(GetPhysicalDeviceQueueFamilyProperties)(hDevice, &ulNbFamilies, a_stFamily);
    for ( i = 0 ; i < ulNbFamilies ; i++ )
    {
        VkBool32 bPresent = VK_TRUE;

        if ( (a_stFamily[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0 )
        {
            continue;
        }
        if ( hSurface != VK_NULL_HANDLE )
        {
            bPresent = VK_FALSE;
            M_VK(GetPhysicalDeviceSurfaceSupportKHR)(hDevice, i, hSurface, &bPresent);
        }
        if ( bPresent )
        {
            return (long)i;
        }
    }
    return -1;
}

/* the device can run the driver: Vulkan 1.3 with dynamic rendering and synchronization2, a
   graphics queue (presenting to the surface, when given), swapchains */
static long fn_bDeviceUsable(VkPhysicalDevice hDevice, VkSurfaceKHR hSurface)
{
    VkPhysicalDeviceProperties stProperties;
    VkPhysicalDeviceVulkan13Features stFeatures13;
    VkPhysicalDeviceFeatures2 stFeatures;
    VkExtensionProperties *d_stExtensions;
    uint32_t ulNbExtensions = 0, i;
    long bSwapchain = 0;

    M_VK(GetPhysicalDeviceProperties)(hDevice, &stProperties);
    if ( stProperties.apiVersion < VK_API_VERSION_1_3 )
    {
        return 0;
    }
    memset(&stFeatures13, 0, sizeof(stFeatures13));
    stFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    memset(&stFeatures, 0, sizeof(stFeatures));
    stFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    stFeatures.pNext = &stFeatures13;
    M_VK(GetPhysicalDeviceFeatures2)(hDevice, &stFeatures);
    if ( !stFeatures13.dynamicRendering || !stFeatures13.synchronization2 )
    {
        return 0;
    }
    M_VK(EnumerateDeviceExtensionProperties)(hDevice, NULL, &ulNbExtensions, NULL);
    d_stExtensions = (VkExtensionProperties *)malloc(sizeof(VkExtensionProperties) * (ulNbExtensions + 1));
    if ( d_stExtensions == NULL )
    {
        return 0;
    }
    M_VK(EnumerateDeviceExtensionProperties)(hDevice, NULL, &ulNbExtensions, d_stExtensions);
    for ( i = 0 ; i < ulNbExtensions ; i++ )
    {
        if ( strcmp(d_stExtensions[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0 )
        {
            bSwapchain = 1;
        }
    }
    free(d_stExtensions);
    return bSwapchain && fn_lFindQueueFamily(hDevice, hSurface) >= 0;
}

/* the device can wait until a present is shown (VK_KHR_present_id and VK_KHR_present_wait,
   with their features): VSync low latency waits for it, else for the frame to be drawn */
static long fn_bHasPresentWait(VkPhysicalDevice hDevice)
{
    VkPhysicalDevicePresentIdFeaturesKHR stPresentId;
    VkPhysicalDevicePresentWaitFeaturesKHR stPresentWait;
    VkPhysicalDeviceFeatures2 stFeatures;
    VkExtensionProperties *d_stExtensions;
    uint32_t ulNbExtensions = 0, i;
    long bId = 0, bWait = 0;

    M_VK(EnumerateDeviceExtensionProperties)(hDevice, NULL, &ulNbExtensions, NULL);
    d_stExtensions = (VkExtensionProperties *)malloc(sizeof(VkExtensionProperties) * (ulNbExtensions + 1));
    if ( d_stExtensions == NULL )
    {
        return 0;
    }
    M_VK(EnumerateDeviceExtensionProperties)(hDevice, NULL, &ulNbExtensions, d_stExtensions);
    for ( i = 0 ; i < ulNbExtensions ; i++ )
    {
        bId |= strcmp(d_stExtensions[i].extensionName, VK_KHR_PRESENT_ID_EXTENSION_NAME) == 0;
        bWait |= strcmp(d_stExtensions[i].extensionName, VK_KHR_PRESENT_WAIT_EXTENSION_NAME) == 0;
    }
    free(d_stExtensions);
    if ( !bId || !bWait )
    {
        return 0;
    }
    memset(&stPresentWait, 0, sizeof(stPresentWait));
    stPresentWait.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;
    memset(&stPresentId, 0, sizeof(stPresentId));
    stPresentId.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
    stPresentId.pNext = &stPresentWait;
    memset(&stFeatures, 0, sizeof(stFeatures));
    stFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    stFeatures.pNext = &stPresentId;
    M_VK(GetPhysicalDeviceFeatures2)(hDevice, &stFeatures);
    return stPresentId.presentId && stPresentWait.presentWait;
}

/* the usable devices, in the order Vulkan lists them */
static long fn_lGetUsableDevices(VkPhysicalDevice a_hDevice[C_lMaxVKDevices], VkSurfaceKHR hSurface)
{
    VkPhysicalDevice a_hAll[C_lMaxVKDevices];
    uint32_t ulNbAll = C_lMaxVKDevices, i;
    long lNbUsable = 0;

    if ( !GLI_fn_bLoadVKInstance() )
    {
        return 0;
    }
    if ( M_VK(EnumeratePhysicalDevices)(GLI_g_hVKInstance, &ulNbAll, a_hAll) < 0 )
    {
        return 0;
    }
    for ( i = 0 ; i < ulNbAll ; i++ )
    {
        if ( fn_bDeviceUsable(a_hAll[i], hSurface) )
        {
            a_hDevice[lNbUsable++] = a_hAll[i];
        }
    }
    return lNbUsable;
}

/* whether a device can run the driver, asked before there is a window for it */
long __cdecl GLI_fn_bHasUsableVKDevice(void)
{
    VkPhysicalDevice a_hDevice[C_lMaxVKDevices];

    return fn_lGetUsableDevices(a_hDevice, VK_NULL_HANDLE) > 0;
}

/* the device of the window: the one ubi.ini names, else the first discrete one, else the first */
static VkPhysicalDevice fn_hChooseDevice(void)
{
    VkPhysicalDevice a_hDevice[C_lMaxVKDevices];
    VkPhysicalDeviceProperties stProperties;
    long lNbDevices, i, lDiscrete = -1;

    lNbDevices = fn_lGetUsableDevices(a_hDevice, GLI_g_hVKSurface);
    for ( i = 0 ; i < lNbDevices ; i++ )
    {
        M_VK(GetPhysicalDeviceProperties)(a_hDevice[i], &stProperties);
        if ( GLI_g_szVKDeviceName[0] != 0 && SDL_strcasecmp(stProperties.deviceName, GLI_g_szVKDeviceName) == 0 )
        {
            return a_hDevice[i];
        }
        if ( lDiscrete < 0 && stProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU )
        {
            lDiscrete = i;
        }
    }
    if ( lNbDevices == 0 )
    {
        return VK_NULL_HANDLE;
    }
    return a_hDevice[lDiscrete >= 0 ? lDiscrete : 0];
}

/*
 ----------------------------------------------------------------------------------------
  Description : the surface of the engine's window, the device and its queue, then the
                renderer (vk_draw.c)
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_fn_bCreateVKDevice(HWND hWnd)
{
    const char *a_szExtension[3];
    uint32_t ulNbExtensions = 0;
    VkPhysicalDeviceVulkan13Features stFeatures13;
    VkPhysicalDeviceVulkan12Features stSupported12, stFeatures12;
    VkPhysicalDeviceFeatures2 stFeatures;
    VkPhysicalDeviceFeatures2 stSupported;
    VkPhysicalDevicePresentIdFeaturesKHR stPresentId;
    VkPhysicalDevicePresentWaitFeaturesKHR stPresentWait;
    long bPresentWait;
    VkDeviceQueueCreateInfo stQueue;
    VkDeviceCreateInfo stInfo;
    float xPriority = 1.0f;
    long bOk = 1;

    if ( GLI_g_hVKDevice != VK_NULL_HANDLE )
    {
        return 1;
    }
    GLI_VK_g_p_stSDLWindow = GAM_fn_p_stGetWindowOfHandle(hWnd);
    if ( GLI_VK_g_p_stSDLWindow == NULL )
    {
        SDL_SetError("no SDL window for the engine's window");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        return 0;
    }
    if ( !GLI_fn_bLoadVKInstance() )
    {
        return 0;
    }
    if ( !SDL_Vulkan_CreateSurface((SDL_Window *)GLI_VK_g_p_stSDLWindow, GLI_g_hVKInstance, NULL, &GLI_g_hVKSurface) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        GLI_g_hVKSurface = VK_NULL_HANDLE;
        return 0;
    }
    GLI_g_hVKPhysicalDevice = fn_hChooseDevice();
    if ( GLI_g_hVKPhysicalDevice == VK_NULL_HANDLE )
    {
        SDL_SetError("no Vulkan 1.3 device presents to the window");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        GLI_fn_vDestroyVKDevice();
        return 0;
    }
    M_VK(GetPhysicalDeviceProperties)(GLI_g_hVKPhysicalDevice, &GLI_g_stVKDeviceProperties);
    M_VK(GetPhysicalDeviceMemoryProperties)(GLI_g_hVKPhysicalDevice, &gs_stMemory);
    GLI_g_ulVKQueueFamily = (unsigned long)fn_lFindQueueFamily(GLI_g_hVKPhysicalDevice, GLI_g_hVKSurface);

    memset(&stQueue, 0, sizeof(stQueue));
    stQueue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    stQueue.queueFamilyIndex = (uint32_t)GLI_g_ulVKQueueFamily;
    stQueue.queueCount = 1;
    stQueue.pQueuePriorities = &xPriority;
    memset(&stFeatures13, 0, sizeof(stFeatures13));
    stFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    stFeatures13.dynamicRendering = VK_TRUE;
    stFeatures13.synchronization2 = VK_TRUE;
    a_szExtension[ulNbExtensions++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    bPresentWait = fn_bHasPresentWait(GLI_g_hVKPhysicalDevice);
    if ( bPresentWait )
    {
        a_szExtension[ulNbExtensions++] = VK_KHR_PRESENT_ID_EXTENSION_NAME;
        a_szExtension[ulNbExtensions++] = VK_KHR_PRESENT_WAIT_EXTENSION_NAME;
        memset(&stPresentWait, 0, sizeof(stPresentWait));
        stPresentWait.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;
        stPresentWait.presentWait = VK_TRUE;
        memset(&stPresentId, 0, sizeof(stPresentId));
        stPresentId.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
        stPresentId.presentId = VK_TRUE;
        stPresentId.pNext = &stPresentWait;
        stFeatures13.pNext = &stPresentId;
    }
    /* clip distances: the resident elements' near plane (vk_hw.c; without them the PC branch
       draws every element) */
    memset(&stSupported, 0, sizeof(stSupported));
    stSupported.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    memset(&stSupported12, 0, sizeof(stSupported12));
    stSupported12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    stSupported.pNext = &stSupported12;
    M_VK(GetPhysicalDeviceFeatures2)(GLI_g_hVKPhysicalDevice, &stSupported);
    memset(&stFeatures, 0, sizeof(stFeatures));
    stFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    stFeatures.features.shaderClipDistance = stSupported.features.shaderClipDistance;
    stFeatures.features.vertexPipelineStoresAndAtomics = stSupported.features.vertexPipelineStoresAndAtomics;
    /* anisotropic filtering, the engine's quality setting (vk_draw.c) */
    stFeatures.features.samplerAnisotropy = stSupported.features.samplerAnisotropy;
    stFeatures.pNext = &stFeatures13;
    /* the modern renderer: every texture in one array, indexed per material, filled while others draw */
    GLI_g_bVKModern = stSupported12.runtimeDescriptorArray && stSupported12.shaderSampledImageArrayNonUniformIndexing
                      && stSupported12.descriptorBindingPartiallyBound && stSupported12.descriptorBindingSampledImageUpdateAfterBind;
    if ( GLI_g_bVKModern )
    {
        memset(&stFeatures12, 0, sizeof(stFeatures12));
        stFeatures12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        stFeatures12.runtimeDescriptorArray = VK_TRUE;
        stFeatures12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        stFeatures12.descriptorBindingPartiallyBound = VK_TRUE;
        stFeatures12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
        stFeatures12.pNext = &stFeatures13;
        stFeatures.pNext = &stFeatures12;
    }
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    stInfo.pNext = &stFeatures;
    stInfo.queueCreateInfoCount = 1;
    stInfo.pQueueCreateInfos = &stQueue;
    stInfo.enabledExtensionCount = ulNbExtensions;
    stInfo.ppEnabledExtensionNames = a_szExtension;
    if ( M_VK(CreateDevice)(GLI_g_hVKPhysicalDevice, &stInfo, NULL, &GLI_g_hVKDevice) != VK_SUCCESS )
    {
        SDL_SetError("vkCreateDevice failed");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        GLI_g_hVKDevice = VK_NULL_HANDLE;
        GLI_fn_vDestroyVKDevice();
        return 0;
    }
    GLI_g_bVKClipDistance = stSupported.features.shaderClipDistance == VK_TRUE;
    GLI_g_bVKVertexStores = stSupported.features.vertexPipelineStoresAndAtomics == VK_TRUE;
    GLI_g_lVKNbAnisotropies = 1;
    if ( stSupported.features.samplerAnisotropy == VK_TRUE )
    {
        while ( GLI_g_lVKNbAnisotropies < C_lVKNbAnisotropies
                && (float)(1 << GLI_g_lVKNbAnisotropies) <= GLI_g_stVKDeviceProperties.limits.maxSamplerAnisotropy )
        {
            GLI_g_lVKNbAnisotropies++;
        }
    }
    GLD_PC_vSetQualityLimit(GLD_PC_C_lQualityAnisotropy, 1L << (GLI_g_lVKNbAnisotropies - 1));
#define GLI_M_VKF(Name)                                                                     \
    GLI_g_stVK.p_fn_##Name = (PFN_vk##Name)M_VK(GetDeviceProcAddr)(GLI_g_hVKDevice, "vk" #Name); \
    if ( GLI_g_stVK.p_fn_##Name == NULL ) { bOk = 0; }
    GLI_M_VKDEVICEFUNCTIONS
#undef GLI_M_VKF
    GLI_g_stVK.p_fn_WaitForPresentKHR =
        bPresentWait ? (PFN_vkWaitForPresentKHR)M_VK(GetDeviceProcAddr)(GLI_g_hVKDevice, "vkWaitForPresentKHR") : NULL;
    if ( !bOk )
    {
        SDL_SetError("Vulkan device functions missing");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: %s", SDL_GetError());
        GLI_fn_vDestroyVKDevice();
        return 0;
    }
    M_VK(GetDeviceQueue)(GLI_g_hVKDevice, (uint32_t)GLI_g_ulVKQueueFamily, 0, &GLI_g_hVKQueue);
    SDL_Log("GliVK: %s%s", GLI_g_stVKDeviceProperties.deviceName,
            GLI_g_stVK.p_fn_WaitForPresentKHR != NULL ? " (present wait)" : "");   /* in the log */

    if ( !GLI_VK_fn_bInitRenderer() )
    {
        GLI_fn_vDestroyVKDevice();
        return 0;
    }
    return 1;
}

void __cdecl GLI_fn_vDestroyVKDevice(void)
{
    if ( GLI_g_hVKDevice != VK_NULL_HANDLE )
    {
        M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
        GLI_fn_vCloseTextureUploads();
        GLI_VK_fn_vCloseHwElements();
        GLI_VK_fn_vCloseRenderer();
        M_VK(DestroyDevice)(GLI_g_hVKDevice, NULL);
        GLI_g_hVKDevice = VK_NULL_HANDLE;
        GLI_g_hVKQueue = VK_NULL_HANDLE;
        GLI_g_stVK.p_fn_WaitForPresentKHR = NULL;
    }
    if ( GLI_g_hVKSurface != VK_NULL_HANDLE )
    {
        SDL_Vulkan_DestroySurface(GLI_g_hVKInstance, GLI_g_hVKSurface, NULL);
        GLI_g_hVKSurface = VK_NULL_HANDLE;
    }
    GLI_g_hVKPhysicalDevice = VK_NULL_HANDLE;
}

/* a memory type of ulTypeBits with the properties; -1 when none */
long __cdecl GLI_fn_lFindVKMemoryType(unsigned long ulTypeBits, VkMemoryPropertyFlags ulFlags)
{
    uint32_t i;

    for ( i = 0 ; i < gs_stMemory.memoryTypeCount ; i++ )
    {
        if ( (ulTypeBits & (1ul << i)) != 0 && (gs_stMemory.memoryTypes[i].propertyFlags & ulFlags) == ulFlags )
        {
            return (long)i;
        }
    }
    return -1;
}

/* a buffer in host-visible coherent memory, mapped for its whole life */
long __cdecl GLI_fn_bCreateVKBuffer(VkDeviceSize ulSize, VkBufferUsageFlags ulUsage, VkBuffer *p_hBuffer,
                                    VkDeviceMemory *p_hMemory, void **p_p_vMapped)
{
    VkBufferCreateInfo stInfo;
    VkMemoryRequirements stNeeds;
    VkMemoryAllocateInfo stAlloc;
    VkMemoryAllocateFlagsInfo stFlags;
    long lType;

    *p_hBuffer = VK_NULL_HANDLE;
    *p_hMemory = VK_NULL_HANDLE;
    *p_p_vMapped = NULL;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    stInfo.size = ulSize;
    stInfo.usage = ulUsage;
    stInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if ( M_VK(CreateBuffer)(GLI_g_hVKDevice, &stInfo, NULL, p_hBuffer) != VK_SUCCESS )
    {
        *p_hBuffer = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(GetBufferMemoryRequirements)(GLI_g_hVKDevice, *p_hBuffer, &stNeeds);
    lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits,
                                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    memset(&stAlloc, 0, sizeof(stAlloc));
    stAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    stAlloc.allocationSize = stNeeds.size;
    stAlloc.memoryTypeIndex = (uint32_t)lType;
    memset(&stFlags, 0, sizeof(stFlags));
    if ( ulUsage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT )
    {
        /* a buffer read through its device address (the scene's instances, VK4) */
        stFlags.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
        stFlags.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        stAlloc.pNext = &stFlags;
    }
    if ( lType < 0 || M_VK(AllocateMemory)(GLI_g_hVKDevice, &stAlloc, NULL, p_hMemory) != VK_SUCCESS )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, *p_hBuffer, NULL);
        *p_hBuffer = VK_NULL_HANDLE;
        *p_hMemory = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(BindBufferMemory)(GLI_g_hVKDevice, *p_hBuffer, *p_hMemory, 0);
    if ( M_VK(MapMemory)(GLI_g_hVKDevice, *p_hMemory, 0, VK_WHOLE_SIZE, 0, p_p_vMapped) != VK_SUCCESS )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, *p_hBuffer, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, *p_hMemory, NULL);
        *p_hBuffer = VK_NULL_HANDLE;
        *p_hMemory = VK_NULL_HANDLE;
        *p_p_vMapped = NULL;
        return 0;
    }
    return 1;
}

/* Adaptive synchro: a frame ready before the vertical blank waits for it, a late one is shown
   at once (FIFO relaxed present, where the device has it), as the OpenGL driver's late swap */
#define C_iSynchroInterval  (-1)

void __cdecl GLI_VK_fn_vSwapBuffers(long bSynchro)
{
    int iInterval = bSynchro ? C_iSynchroInterval : 0;

#if defined(USE_PROFILER)
    /* R2_PRF_NOVSYNC=1: never wait for the vertical blank, to measure a frame's own time */
    if ( SDL_getenv("R2_PRF_NOVSYNC") != NULL )
    {
        iInterval = 0;
    }
    /* R2_PRF_FRAMECOST=MS: that much more work per frame (busy), to see a slower machine */
    {
        static long s_lCostMs = -1;

        if ( s_lCostMs < 0 )
        {
            const char *szCost = SDL_getenv("R2_PRF_FRAMECOST");
            s_lCostMs = szCost != NULL ? atol(szCost) : 0;
        }
        if ( s_lCostMs > 0 )
        {
            Uint64 ulEnd = SDL_GetPerformanceCounter() + SDL_GetPerformanceFrequency() * (Uint64)s_lCostMs / 1000;

            PRF_fn_vStartChrono(PRF_C_ulFctFrameWait, PRF_C_pvMisc);
            while ( SDL_GetPerformanceCounter() < ulEnd )
            {
            }
            PRF_fn_vStopChrono(PRF_C_ulFctFrameWait, PRF_C_pvMisc);
        }
    }
#endif /* USE_PROFILER */

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE )
    {
        return;
    }
    PRF_fn_vStartChrono(PRF_C_ulFctFlip, PRF_C_pvGetDevice);
    GLI_fn_vPresentFrame(iInterval, bSynchro == 2);
    PRF_fn_vStopChrono(PRF_C_ulFctFlip, PRF_C_pvGetDevice);
}

/* Client and screen rectangles of the window in pixels */
static void fn_vReadWindowRects(void)
{
    int iW = 0, iH = 0, iX = 0, iY = 0;

    SDL_GetWindowSizeInPixels((SDL_Window *)GLI_VK_g_p_stSDLWindow, &iW, &iH);
    SDL_GetWindowPosition((SDL_Window *)GLI_VK_g_p_stSDLWindow, &iX, &iY);
    GLI_g_ClientRect.left = 0;
    GLI_g_ClientRect.top = 0;
    GLI_g_ClientRect.right = iW;
    GLI_g_ClientRect.bottom = iH;
    GLI_g_ScreenRect.left = iX;
    GLI_g_ScreenRect.top = iY;
    GLI_g_ScreenRect.right = iX + iW;
    GLI_g_ScreenRect.bottom = iY + iH;
}

/*
 ----------------------------------------------------------------------------------------
  Description : (re)creates the device in the display mode width x height, fullscreen: the
                swapchain at the window's size. Returns 0 on success, an error code otherwise.
 ----------------------------------------------------------------------------------------
 */
int __cdecl GLI_VK_CreateOrResetDevice(HWND hwnd, LONG width, LONG height, LONG bpp)
{
    SDL_Window *p_stWindow;

    GLI_g_SavedWidth = width;
    GLI_g_SavedHeight = height;
    GLI_g_SavedBpp = bpp;
    if ( !GLI_fn_bCreateVKDevice(hwnd) )
    {
        return C_hrFail;
    }
    p_stWindow = (SDL_Window *)GLI_VK_g_p_stSDLWindow;

    if ( !GLI_fn_bSetFullscreenMode(p_stWindow, width, height) )
    {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliVK: fullscreen %ldx%ld: %s", (long)width,
                     (long)height, SDL_GetError());
        return C_hrFail;
    }
    SDL_SyncWindow(p_stWindow);
    fn_vReadWindowRects();
    GLI_g_ClientRect.right = width;
    GLI_g_ClientRect.bottom = height;
    GLI_g_ScreenRect = GLI_g_ClientRect;

    GLI_VK_fn_vResetRenderStates();
    GLI_VK_fn_vSetViewport(GLI_g_ClientRect.right - GLI_g_ClientRect.left,
                        GLI_g_ClientRect.bottom - GLI_g_ClientRect.top);
    GLI_fn_bCreateSwapchain();      /* none while the window has no size: frames wait for one */
    return 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description : releases the device: the textures always (the engine loads them again
                after a reset), the device and fullscreen with bReleaseAll (the Direct3D 6
                driver releases DirectDraw and its exclusive mode then)
 ----------------------------------------------------------------------------------------
 */
int __cdecl GLI_VK_ReleaseDeviceObjects(int releaseDirectDraw)
{
    GLI_VK_DRV_vUnLoadTextures();
    if ( (releaseDirectDraw & 0xff) != 0 )
    {
        if ( GLI_VK_g_p_stSDLWindow != NULL
             && (SDL_GetWindowFlags((SDL_Window *)GLI_VK_g_p_stSDLWindow) & SDL_WINDOW_FULLSCREEN) )
        {
            SDL_SetWindowFullscreen((SDL_Window *)GLI_VK_g_p_stSDLWindow, false);
        }
        GLI_fn_vDestroyVKDevice();
    }
    return 0;
}

/* The back buffer is not accessible to the CPU (the exe never locks it) */
int __cdecl GLI_VK_DRV_bLockDevice(void **screen, long *pitch)
{
    (void)screen;
    (void)pitch;
    return 0;
}

int __cdecl GLI_VK_DRV_bUnlockDevice(void)
{
    return 0;
}

void __cdecl GLI_VK_DRV_vClearDevice(int clearZBuffer, int clearColor, unsigned long color)
{
    if ( GLI_xIsGliInit() == 0 )
    {
        return;
    }
    GLI_VK_fn_vClearBuffers(clearZBuffer, clearColor, color);
}

void __cdecl GLI_VK_DRV_vFlipDevice(void)
{
    if ( GLI_xIsGliInit() == 0 || GLI_g_ActivateGliFlag == 0 )
    {
        return;
    }
    GLI_BIG_GLOBALS->lAMirrorIsDetected = 0;
    GLI_BIG_GLOBALS->lDisplayMenuIsDetected = 0;
    GLI_VK_fn_vSwapBuffers(1);
}

#define C_ulGliCapsSoftwareSync     0x40u

void __cdecl GLI_VK_DRV_vFlipDeviceWithSyncro(void)
{
    tdstGliCaps *p_stCaps = &GLI_g_stCaps;
    int iWaitFrames;

    if ( GLI_xIsGliInit() == 0 || GLI_g_ActivateGliFlag == 0 )
    {
        return;
    }
    GLI_BIG_GLOBALS->lAMirrorIsDetected = 0;
    GLI_BIG_GLOBALS->lDisplayMenuIsDetected = 0;

    if ( GLD_PC_lGetVerticalSyncInEffect() == 0 )
    {
        /* the engine's setting: no wait, the display runs as fast as it can */
        GLI_VK_fn_vSwapBuffers(0);
        return;
    }
    if ( (p_stCaps->ulDriverCaps & C_ulGliCapsSoftwareSync) != 0 )
    {
        /* no measured refresh rate: the engine times the frame itself */
        GLI_VK_fn_vSwapBuffers(0);
        GLD_vSimulateFlipSynchroWithoutVSync(1);
    }
    else
    {
        /* 2: low latency (fewest swapchain images, waits until the frame is drawn) */
        GLI_VK_fn_vSwapBuffers(GLD_PC_lGetVerticalSyncInEffect() == 2 ? 2 : 1);
    }

    /* Further frames to wait (Direct3D 6: further vertical blanks); a present cannot wait
       for a blank without showing a frame, so they are timed as without vertical sync */
    iWaitFrames = GLD_fn_lComputeWaitFrameForSmoothSynchro(0) - 1;
    if ( iWaitFrames > 0 )
    {
        GLD_vSimulateFlipSynchroWithoutVSync(iWaitFrames);
    }
}

void __cdecl GLI_VK_DRV_vPrepareForGliFullScreen(void *hwnd)
{
    if ( GLI_xIsGliInit() == 0 )
    {
        return;
    }
    GLI_VK_ReleaseDeviceObjects(0);
    GLI_g_WindowHandle = hwnd;
    GLI_VK_CreateOrResetDevice(hwnd, GLI_g_SavedWidth, GLI_g_SavedHeight, GLI_g_SavedBpp);
    GLI_VK_DRV_vClearDevice(0, 1, 0);
    GLI_VK_fn_vSwapBuffers(1);
    GLI_vReloadTextures();
}

int __cdecl GLI_VK_DRV_bBeginScene(void)
{
    GLI_SetBeginSceneOpaqueTextureState();
    GLI_VK_fn_vKeepBars(GLI_DrawBlackPolygons);
    return 1;
}

int __cdecl GLI_VK_DRV_bEndScene(void)
{
    return 1;
}
