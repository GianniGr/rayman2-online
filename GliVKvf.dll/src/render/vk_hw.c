/*
 ----------------------------------------------------------------------------------------
  vk_hw.c : the hardware transform-and-lighting entry points of the Vulkan driver, beside
  the 42 of the PC branch (Rayman2.exe/include/GLI/hwdrv_st.h; announced by the driver
  information "Hardware", vk_drv.c). The engine binds them all and takes its hardware
  branch for what they accept.

  Elements (docs/PLAN.md "Vulkan renderer", step V1c): each indexed-triangle element the
  engine loads becomes resident, as the console branch's platform element: its vertices
  (position, normal, UV, tangent) and its 16-bit indices in device-local memory, filled
  through the texture uploads' staging buffer. The memory comes in chunks shared by many
  elements (one allocation per element would run out of the device's allocations), each
  with a list of its free ranges.
  Draws (V1d): the camera and the object's matrix kept as set, each element drawn with the
  device states the PC branch's material selection set and the CPU's colours per point of
  the object (GLI_HwElement.vert), in the frame's order among the PC branch's draws. The
  driver's z-sorted list (transparent draws, added to the frame at its end) stays on the PC
  branch. The material table and the light buffer (V1e) come next.
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"
#include "GLI/hwdrv_st.h"
#include "GliDX6vf/GLI_HwShared.h"
#include "GliDX6vf/GliDX6vf_State.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* a vertex of a resident element (GliDX6vf/GLI_HwShared.h) */
#define C_ulHwVertexBytes       ((VkDeviceSize)GLI_C_ulHwVertexBytes)

/* the per-draw data: GliDX6vf/GLI_HwShared.h (GLI_tdstHwDrawData) */
#define C_ulHwChunkSize         0x1000000u  /* 16 MB, larger for a larger element */
#define C_ulHwAlign             16u
#define C_lHwMaxChunks          256

/* a chunk of device-local memory holding elements' vertices and indices */
typedef struct GLI_tdstHwChunk_
{
    VkBuffer        hBuffer;
    VkDeviceMemory  hMemory;
    VkDeviceSize    ulSize;
    GLI_tdstHwRanges stFree;        /* its free ranges (GliDX6vf/GLI_HwShared.h) */
} GLI_tdstHwChunk;

/* a resident element: one range of a chunk, the vertices then the indices */
struct GLI_tdstHwElement_
{
    long            lChunk;
    VkDeviceSize    ulOffset;
    VkDeviceSize    ulSize;
    VkDeviceSize    ulIndexOffset;  /* in the chunk's buffer */
    long            lNbVertices;
    long            lNbIndices;
};

static GLI_tdstHwChunk gs_a_stChunk[C_lHwMaxChunks];
static long gs_lNbChunks = 0;
static long gs_bFreedSinceIdle = 0;     /* a range freed: in-flight frames may still read it */

/* the log's counts: resident now, and made since the last report */
static long gs_lNbElements = 0;
static long gs_lNbVertices = 0;
static long gs_lNbTriangles = 0;
static long gs_lNewElements = 0;
static long gs_lNewWithoutNormals = 0;
static long gs_lNewRefused = 0;

/* the camera and the object of the next draws */
static GLI_tdstHwCamera gs_stCamera;
static GLI_tdstHwObject gs_stObject;

static GLI_tdstHwObjectLight gs_a_stObjectLight[GLI_C_lHwMaxObjectLights];
static long gs_lNbObjectLights = 0;

/* ---- chunks ------------------------------------------------------------------------ */

static long fn_bCreateChunk(GLI_tdstHwChunk *p_stChunk, VkDeviceSize ulSize)
{
    VkBufferCreateInfo stInfo;
    VkMemoryRequirements stNeeds;
    VkMemoryAllocateInfo stAlloc;
    long lType;

    memset(p_stChunk, 0, sizeof(*p_stChunk));
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    stInfo.size = ulSize;
    stInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    stInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if ( M_VK(CreateBuffer)(GLI_g_hVKDevice, &stInfo, NULL, &p_stChunk->hBuffer) != VK_SUCCESS )
    {
        p_stChunk->hBuffer = VK_NULL_HANDLE;
        return 0;
    }
    M_VK(GetBufferMemoryRequirements)(GLI_g_hVKDevice, p_stChunk->hBuffer, &stNeeds);
    lType = GLI_fn_lFindVKMemoryType(stNeeds.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    memset(&stAlloc, 0, sizeof(stAlloc));
    stAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    stAlloc.allocationSize = stNeeds.size;
    stAlloc.memoryTypeIndex = (uint32_t)lType;
    if ( lType < 0 || !GLI_fn_bHwInitRanges(&p_stChunk->stFree, ulSize)
         || M_VK(AllocateMemory)(GLI_g_hVKDevice, &stAlloc, NULL, &p_stChunk->hMemory) != VK_SUCCESS )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, p_stChunk->hBuffer, NULL);
        GLI_fn_vHwCloseRanges(&p_stChunk->stFree);
        memset(p_stChunk, 0, sizeof(*p_stChunk));
        return 0;
    }
    M_VK(BindBufferMemory)(GLI_g_hVKDevice, p_stChunk->hBuffer, p_stChunk->hMemory, 0);
    p_stChunk->ulSize = ulSize;
    return 1;
}

static void fn_vDestroyChunk(GLI_tdstHwChunk *p_stChunk)
{
    if ( p_stChunk->hBuffer != VK_NULL_HANDLE )
    {
        M_VK(DestroyBuffer)(GLI_g_hVKDevice, p_stChunk->hBuffer, NULL);
        M_VK(FreeMemory)(GLI_g_hVKDevice, p_stChunk->hMemory, NULL);
    }
    GLI_fn_vHwCloseRanges(&p_stChunk->stFree);
    memset(p_stChunk, 0, sizeof(*p_stChunk));
}

/* after ranges were freed: the device idle (the frames in flight may still read them) */
static void fn_vWaitForFreedRanges(void)
{
    if ( gs_bFreedSinceIdle )
    {
        M_VK(DeviceWaitIdle)(GLI_g_hVKDevice);
        gs_bFreedSinceIdle = 0;
    }
}

/* a range of any chunk, a new chunk made when none has room; the chunk's index, -1: none */
static long fn_lAllocRange(VkDeviceSize ulSize, VkDeviceSize *p_ulOffset)
{
    long lChunk;

    fn_vWaitForFreedRanges();
    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        if ( gs_a_stChunk[lChunk].hBuffer != VK_NULL_HANDLE && GLI_fn_bHwTakeRange(&gs_a_stChunk[lChunk].stFree, ulSize, p_ulOffset) )
        {
            return lChunk;
        }
    }
    for ( lChunk = 0 ; lChunk < gs_lNbChunks && gs_a_stChunk[lChunk].hBuffer != VK_NULL_HANDLE ; lChunk++ )
    {
    }
    if ( lChunk == C_lHwMaxChunks
         || !fn_bCreateChunk(&gs_a_stChunk[lChunk], ulSize > C_ulHwChunkSize ? ulSize : C_ulHwChunkSize) )
    {
        return -1;
    }
    if ( lChunk == gs_lNbChunks )
    {
        gs_lNbChunks++;
    }
    GLI_fn_bHwTakeRange(&gs_a_stChunk[lChunk].stFree, ulSize, p_ulOffset);
    return lChunk;
}

/* ---- entry points ------------------------------------------------------------------ */

GLI_tdxHandleToHwElement __cdecl GLI_VK_DRV_xLoadElementIndexedTriangles(const GLI_tdstHwElementDesc *p_stElement)
{
    struct GLI_tdstHwElement_ *p_stHw;
    VkDeviceSize ulVertexBytes, ulIndexBytes;
    void *p_vVertices, *p_vIndices;
    long lIndex;

    if ( GLI_g_hVKDevice == VK_NULL_HANDLE || p_stElement == NULL || p_stElement->lNbVertices <= 0
         || p_stElement->lNbTriangles <= 0 || p_stElement->d_xPosition == NULL || p_stElement->d_xUV == NULL
         || p_stElement->d_uwIndex == NULL )
    {
        gs_lNewRefused++;
        return NULL;
    }
    for ( lIndex = 0 ; lIndex < 3 * p_stElement->lNbTriangles ; lIndex++ )
    {
        if ( p_stElement->d_uwIndex[lIndex] >= p_stElement->lNbVertices )
        {
            gs_lNewRefused++;
            return NULL;
        }
    }
    p_stHw = (struct GLI_tdstHwElement_ *)malloc(sizeof(struct GLI_tdstHwElement_));
    if ( p_stHw == NULL )
    {
        gs_lNewRefused++;
        return NULL;
    }
    ulVertexBytes = (VkDeviceSize)p_stElement->lNbVertices * C_ulHwVertexBytes;
    ulIndexBytes = (VkDeviceSize)p_stElement->lNbTriangles * 3 * sizeof(unsigned short);
    p_stHw->ulSize = (ulVertexBytes + ulIndexBytes + (C_ulHwAlign - 1)) & ~(VkDeviceSize)(C_ulHwAlign - 1);
    p_stHw->lChunk = fn_lAllocRange(p_stHw->ulSize, &p_stHw->ulOffset);
    if ( p_stHw->lChunk < 0 )
    {
        free(p_stHw);
        gs_lNewRefused++;
        return NULL;
    }
    p_stHw->ulIndexOffset = p_stHw->ulOffset + ulVertexBytes;
    p_stHw->lNbVertices = p_stElement->lNbVertices;
    p_stHw->lNbIndices = 3 * p_stElement->lNbTriangles;

    p_vVertices = GLI_fn_p_vBufferUpload(gs_a_stChunk[p_stHw->lChunk].hBuffer, p_stHw->ulOffset, ulVertexBytes);
    if ( p_vVertices != NULL )
    {
        GLI_fn_vHwBuildVertices(p_stElement, (float *)p_vVertices);
    }
    p_vIndices = GLI_fn_p_vBufferUpload(gs_a_stChunk[p_stHw->lChunk].hBuffer, p_stHw->ulIndexOffset, ulIndexBytes);
    if ( p_vVertices == NULL || p_vIndices == NULL )
    {
        GLI_fn_vHwGiveRange(&gs_a_stChunk[p_stHw->lChunk].stFree, p_stHw->ulOffset, p_stHw->ulSize);
        free(p_stHw);
        gs_lNewRefused++;
        return NULL;
    }
    memcpy(p_vIndices, p_stElement->d_uwIndex, (size_t)ulIndexBytes);

    gs_lNbElements++;
    gs_lNbVertices += p_stHw->lNbVertices;
    gs_lNbTriangles += p_stElement->lNbTriangles;
    gs_lNewElements++;
    if ( p_stElement->d_xNormal == NULL )
    {
        gs_lNewWithoutNormals++;
    }
    return p_stHw;
}

void __cdecl GLI_VK_DRV_vFreeElement(GLI_tdxHandleToHwElement hElement)
{
    if ( hElement == NULL )
    {
        return;
    }
    if ( hElement->lChunk >= 0 && hElement->lChunk < gs_lNbChunks && gs_a_stChunk[hElement->lChunk].hBuffer != VK_NULL_HANDLE )
    {
        GLI_fn_vHwGiveRange(&gs_a_stChunk[hElement->lChunk].stFree, hElement->ulOffset, hElement->ulSize);
        gs_bFreedSinceIdle = 1;
        gs_lNbElements--;
        gs_lNbVertices -= hElement->lNbVertices;
        gs_lNbTriangles -= hElement->lNbIndices / 3;
    }
    free(hElement);
}

long __cdecl GLI_VK_fn_bGetElement(GLI_tdxHandleToHwElement hElement, GLI_tdstVKElement *p_stPlace)
{
    if ( hElement == NULL || hElement->lChunk < 0 || hElement->lChunk >= gs_lNbChunks
         || gs_a_stChunk[hElement->lChunk].hBuffer == VK_NULL_HANDLE )
    {
        return 0;
    }
    p_stPlace->hBuffer = gs_a_stChunk[hElement->lChunk].hBuffer;
    p_stPlace->ulVertexOffset = hElement->ulOffset;
    p_stPlace->ulIndexOffset = hElement->ulIndexOffset;
    p_stPlace->ulNbVertices = (uint32_t)hElement->lNbVertices;
    p_stPlace->ulNbIndices = (uint32_t)hElement->lNbIndices;
    return 1;
}

void __cdecl GLI_VK_fn_vReportHwElements(void)
{
    VkDeviceSize ulBytes = 0;
    long lChunk;

    if ( gs_lNewElements == 0 && gs_lNewRefused == 0 )
    {
        return;
    }
    /* the copies sent before the frame that draws the elements */
    GLI_fn_vFlushTextureUploads();
    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        ulBytes += gs_a_stChunk[lChunk].ulSize;
    }
    SDL_Log("GliVK: %ld elements resident (%ld vertices, %ld triangles, %ld chunks, %lu MB); "
            "%ld new, %ld of them without the object's normals, %ld refused",
            gs_lNbElements, gs_lNbVertices, gs_lNbTriangles, gs_lNbChunks, (unsigned long)(ulBytes >> 20),
            gs_lNewElements, gs_lNewWithoutNormals, gs_lNewRefused);
    GLI_fn_vReportHwCheck();
    gs_lNewElements = 0;
    gs_lNewWithoutNormals = 0;
    gs_lNewRefused = 0;
}

void __cdecl GLI_VK_fn_vCloseHwElements(void)
{
    long lChunk;

    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        fn_vDestroyChunk(&gs_a_stChunk[lChunk]);
    }
    gs_lNbChunks = 0;
    gs_lNbElements = gs_lNbVertices = gs_lNbTriangles = 0;
}

/* ---- interface only so far (V1d, V1e) ----------------------------------------------- */

void __cdecl GLI_VK_DRV_vSetMaterial(long lIndex, const GLI_tdstHwMaterial *p_stMaterial)
{
    (void)lIndex;
    (void)p_stMaterial;
}

void __cdecl GLI_VK_DRV_vFreeMaterials(void)
{
}

void __cdecl GLI_VK_DRV_vSetCamera(const GLI_tdstHwCamera *p_stCamera)
{
    if ( p_stCamera != NULL )
    {
        gs_stCamera = *p_stCamera;
    }
}

void __cdecl GLI_VK_DRV_vSetLights(long lNbLights, const GLI_tdstHwLight *d_stLight)
{
    (void)lNbLights;
    (void)d_stLight;
}

void __cdecl GLI_VK_DRV_vSetObjectMatrix(const GLI_tdstHwObject *p_stObject)
{
    if ( p_stObject != NULL )
    {
        gs_stObject = *p_stObject;
    }
}

void __cdecl GLI_VK_DRV_vSetObjectLights(long lNbLights, const GLI_tdstHwObjectLight *d_stLight)
{
    if ( lNbLights < 0 || d_stLight == NULL )
    {
        lNbLights = 0;
    }
    if ( lNbLights > GLI_C_lHwMaxObjectLights )
    {
        lNbLights = GLI_C_lHwMaxObjectLights;
    }
    memcpy(gs_a_stObjectLight, d_stLight, (size_t)lNbLights * sizeof(GLI_tdstHwObjectLight));
    gs_lNbObjectLights = lNbLights;
}

/* an element's draw, a morph's when hEnd is not NULL (its ratio xRatio) */
static long fn_bSendElement(GLI_tdxHandleToHwElement hElement, GLI_tdxHandleToHwElement hEnd, float xRatio,
                            long lMaterial, const GLI_tdstHwDraw *p_stDraw)
{
    GLI_tdstHwDrawData *p_stData;
    VkDeviceSize ulBytes;
    uint32_t ulOffset;
    VkBuffer hEndBuffer = VK_NULL_HANDLE;
    VkDeviceSize ulEndVertexOffset = 0;

    /* the PC branch draws what this cannot: no clip distances, and what GLI_fn_bHwDrawable refuses */
    if ( hElement == NULL || !GLI_g_bVKClipDistance || !GLI_fn_bHwDrawable(lMaterial, p_stDraw)
         || hElement->lChunk < 0 || hElement->lChunk >= gs_lNbChunks || gs_a_stChunk[hElement->lChunk].hBuffer == VK_NULL_HANDLE )
    {
        return 0;
    }
    if ( hEnd != NULL )
    {
        /* the end element's vertices in the start's order (the engine checked their faces) */
        if ( hEnd->lChunk < 0 || hEnd->lChunk >= gs_lNbChunks || gs_a_stChunk[hEnd->lChunk].hBuffer == VK_NULL_HANDLE
             || hEnd->lNbVertices != hElement->lNbVertices )
        {
            return 0;
        }
        hEndBuffer = gs_a_stChunk[hEnd->lChunk].hBuffer;
        ulEndVertexOffset = hEnd->ulOffset;
    }
    if ( GLI_g_bVKWithheld )
    {
        return 1;       /* the modern renderer draws it */
    }
    ulBytes = (VkDeviceSize)GLI_fn_ulHwDrawDataBytes(p_stDraw, gs_lNbObjectLights);
    p_stData = (GLI_tdstHwDrawData *)GLI_fn_p_ucAllocHwData(ulBytes, &ulOffset);
    if ( p_stData == NULL )
    {
        return 0;
    }
    GLI_fn_vHwBuildDrawData(p_stData, &gs_stCamera, &gs_stObject, gs_a_stObjectLight, gs_lNbObjectLights, p_stDraw);
    if ( hEnd != NULL )
    {
        memcpy(&p_stData->a4_ulLights[3], &xRatio, sizeof(float));
    }
    return GLI_VK_fn_bDrawHwElement(gs_a_stChunk[hElement->lChunk].hBuffer, hElement->ulOffset, hElement->ulIndexOffset,
                                   hEndBuffer, ulEndVertexOffset, (uint32_t)hElement->lNbIndices, ulOffset, p_stDraw->lCull, gs_stCamera.a4_xClipWindow);
}

long __cdecl GLI_VK_DRV_xSendElementIndexedTriangles(GLI_tdxHandleToHwElement hElement, long lMaterial,
                                                                         const GLI_tdstHwDraw *p_stDraw)
{
    return fn_bSendElement(hElement, NULL, 0.0f, lMaterial, p_stDraw);
}

/* a morph's element: hStart's points and normals moved towards hEnd's by xRatio (hwdrv_st.h) */
long __cdecl GLI_VK_DRV_xSendElementMorphTriangles(GLI_tdxHandleToHwElement hStart,
                                                                       GLI_tdxHandleToHwElement hEnd, MTH_tdxReal xRatio,
                                                                       long lMaterial, const GLI_tdstHwDraw *p_stDraw)
{
    return fn_bSendElement(hStart, hEnd, xRatio, lMaterial, p_stDraw);
}
