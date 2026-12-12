/*
 ----------------------------------------------------------------------------------------
  ogl_hw.c : the hardware transform-and-lighting entry points of the OpenGL driver, beside
  the 42 of the PC branch (Rayman2.exe/include/GLI/hwdrv_st.h; announced by the driver
  information "Hardware", ogl_drv.c), in the Vulkan driver's form (GliVKvf.dll
  src/render/vk_hw.c). The engine binds them all and takes its hardware branch for what they
  accept; a draw they refuse is drawn by the PC branch.

  Elements: each indexed-triangle element the engine loads becomes resident, as the console
  branch's platform element: its vertices (position, normal, UV, tangent, the object's point;
  made by the code both drivers share, hw_shared.c) and its 16-bit indices in a buffer object.
  The buffers come in chunks shared by many elements, each with a list of its free ranges.
  GL orders the uploads and the frees after the draws that read them: nothing waits here.
  Draws: the camera, the object's matrix and its lights are kept as set; a draw's data
  (hw_shared.c, the Vulkan driver's) goes with the element to ogl_draw.c, which draws it by
  the element shaders (GLI_HwElement.vert, GLI_HwLight.glsl) under the PC branch's states. A
  draw they cannot take (GLI_fn_bHwDrawable) is refused: the PC branch draws it.
 ----------------------------------------------------------------------------------------
 */
#include "GliGL3vf/GliGL3vf.h"
#include "GliGL3vf/GLI_HwShared.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#define C_ulHwChunkSize         0x1000000u  /* 16 MB, larger for a larger element */
#define C_ulHwAlign             16u
#define C_lHwMaxChunks          256
#define C_ulHwDrawRange         0x10000u    /* the most one draw's data takes (2500 points of an object) */

/* a chunk: a buffer object holding elements' vertices and indices */
typedef struct GLI_tdstHwChunk_
{
    GLuint          uiBuffer;       /* 0: none */
    uint64_t        ulSize;
    GLI_tdstHwRanges stFree;
} GLI_tdstHwChunk;

/* a resident element: one range of a chunk, the vertices then the indices */
struct GLI_tdstHwElement_
{
    long            lChunk;         /* -1: its chunk was freed with the context */
    uint64_t        ulOffset;
    uint64_t        ulSize;
    uint64_t        ulIndexOffset;  /* in the chunk's buffer */
    long            lNbVertices;
    long            lNbIndices;
    float           a4_xSphere[4];  /* its points' bounding sphere (GLI_fn_vHwBoundingSphere): the
                                       shadow map's casters (ogl_draw.c) */
};

static GLI_tdstHwChunk gs_a_stChunk[C_lHwMaxChunks];
static long gs_lNbChunks = 0;

/* counts for the log (GLI_fn_vReportHwElements) */
static long gs_lNbElements = 0;
static long gs_lNbVertices = 0;
static long gs_lNbTriangles = 0;
static long gs_lNewElements = 0;
static long gs_lNewWithoutNormals = 0;
static long gs_lNewRefused = 0;

/* the state the draws take, as set */
static GLI_tdstHwCamera gs_stCamera;
static GLI_tdstHwObject gs_stObject;
static GLI_tdstHwObjectLight gs_a_stObjectLight[GLI_C_lHwMaxObjectLights];
static long gs_lNbObjectLights = 0;

/* a draw's data, before it goes to the ring (ogl_draw.c) */
static uint32_t gs_a_ulDrawData[C_ulHwDrawRange / sizeof(uint32_t)];

/* ---- chunks ------------------------------------------------------------------------ */

static long fn_bCreateChunk(GLI_tdstHwChunk *p_stChunk, uint64_t ulSize)
{
    memset(p_stChunk, 0, sizeof(*p_stChunk));
    if ( !GLI_fn_bHwInitRanges(&p_stChunk->stFree, ulSize) )
    {
        return 0;
    }
    GLI_g_stGL.p_fn_GenBuffers(1, &p_stChunk->uiBuffer);
    GLI_g_stGL.p_fn_BindBuffer(GL_COPY_WRITE_BUFFER, p_stChunk->uiBuffer);
    GLI_g_stGL.p_fn_BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)ulSize, NULL, GL_STATIC_DRAW);
    GLI_g_stGL.p_fn_BindBuffer(GL_COPY_WRITE_BUFFER, 0);
    if ( p_stChunk->uiBuffer == 0 || GLI_g_stGL.p_fn_GetError() != GL_NO_ERROR )
    {
        if ( p_stChunk->uiBuffer != 0 )
        {
            GLI_g_stGL.p_fn_DeleteBuffers(1, &p_stChunk->uiBuffer);
        }
        GLI_fn_vHwCloseRanges(&p_stChunk->stFree);
        memset(p_stChunk, 0, sizeof(*p_stChunk));
        return 0;
    }
    p_stChunk->ulSize = ulSize;
    return 1;
}

static void fn_vDestroyChunk(GLI_tdstHwChunk *p_stChunk)
{
    if ( p_stChunk->uiBuffer != 0 )
    {
        GLI_g_stGL.p_fn_DeleteBuffers(1, &p_stChunk->uiBuffer);
    }
    GLI_fn_vHwCloseRanges(&p_stChunk->stFree);
    memset(p_stChunk, 0, sizeof(*p_stChunk));
}

/* a range of any chunk, a new chunk made when none has room; the chunk's index, -1: none */
static long fn_lAllocRange(uint64_t ulSize, uint64_t *p_ulOffset)
{
    long lChunk;

    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        if ( gs_a_stChunk[lChunk].uiBuffer != 0 && GLI_fn_bHwTakeRange(&gs_a_stChunk[lChunk].stFree, ulSize, p_ulOffset) )
        {
            return lChunk;
        }
    }
    for ( lChunk = 0 ; lChunk < gs_lNbChunks && gs_a_stChunk[lChunk].uiBuffer != 0 ; lChunk++ )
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

/* ---- the driver's side ------------------------------------------------------------- */

/* the elements made since the last report, in the log (at the frame's beginning) */
void __cdecl GLI_fn_vReportHwElements(void)
{
    uint64_t ulBytes = 0;
    long lChunk;

    if ( gs_lNewElements == 0 && gs_lNewRefused == 0 )
    {
        return;
    }
    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        ulBytes += gs_a_stChunk[lChunk].ulSize;
    }
    SDL_Log("GliGL3: %ld elements resident (%ld vertices, %ld triangles, %ld chunks, %lu MB); "
            "%ld new, %ld of them without the object's normals, %ld refused",
            gs_lNbElements, gs_lNbVertices, gs_lNbTriangles, gs_lNbChunks, (unsigned long)(ulBytes >> 20),
            gs_lNewElements, gs_lNewWithoutNormals, gs_lNewRefused);
    gs_lNewElements = 0;
    gs_lNewWithoutNormals = 0;
    gs_lNewRefused = 0;
}

/* the context goes: the chunks with it; the elements stay until the engine frees them */
void __cdecl GLI_fn_vCloseHwElements(void)
{
    long lChunk;

    for ( lChunk = 0 ; lChunk < gs_lNbChunks ; lChunk++ )
    {
        fn_vDestroyChunk(&gs_a_stChunk[lChunk]);
    }
    gs_lNbChunks = 0;
    gs_lNbElements = gs_lNbVertices = gs_lNbTriangles = 0;
}

/* ---- entry points ------------------------------------------------------------------ */

__declspec(dllexport) GLI_tdxHandleToHwElement __cdecl GLI_DRV_xLoadElementIndexedTriangles(const GLI_tdstHwElementDesc *p_stElement)
{
    struct GLI_tdstHwElement_ *p_stHw;
    uint64_t ulVertexBytes, ulIndexBytes;
    float *d_xVertex;
    long lIndex;

    if ( GLI_g_hGLContext == NULL || p_stElement == NULL || p_stElement->lNbVertices <= 0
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
    ulVertexBytes = (uint64_t)p_stElement->lNbVertices * GLI_C_ulHwVertexBytes;
    ulIndexBytes = (uint64_t)p_stElement->lNbTriangles * 3 * sizeof(unsigned short);
    p_stHw = (struct GLI_tdstHwElement_ *)malloc(sizeof(struct GLI_tdstHwElement_));
    d_xVertex = (float *)malloc((size_t)ulVertexBytes);
    if ( p_stHw == NULL || d_xVertex == NULL )
    {
        free(p_stHw);
        free(d_xVertex);
        gs_lNewRefused++;
        return NULL;
    }
    p_stHw->ulSize = (ulVertexBytes + ulIndexBytes + (C_ulHwAlign - 1)) & ~(uint64_t)(C_ulHwAlign - 1);
    p_stHw->lChunk = fn_lAllocRange(p_stHw->ulSize, &p_stHw->ulOffset);
    if ( p_stHw->lChunk < 0 )
    {
        free(p_stHw);
        free(d_xVertex);
        gs_lNewRefused++;
        return NULL;
    }
    p_stHw->ulIndexOffset = p_stHw->ulOffset + ulVertexBytes;
    p_stHw->lNbVertices = p_stElement->lNbVertices;
    p_stHw->lNbIndices = 3 * p_stElement->lNbTriangles;
    GLI_fn_vHwBoundingSphere(p_stElement, p_stHw->a4_xSphere);

    /* the copy target: no binding the draws use is changed */
    GLI_fn_vHwBuildVertices(p_stElement, d_xVertex);
#if defined(RAYMAN2_PERFORMANCE)
    GLI_fn_vFlushDraws(0);  /* the element draws kept back may read the range written below */
#endif /* RAYMAN2_PERFORMANCE */
    GLI_g_stGL.p_fn_BindBuffer(GL_COPY_WRITE_BUFFER, gs_a_stChunk[p_stHw->lChunk].uiBuffer);
    GLI_g_stGL.p_fn_BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)p_stHw->ulOffset, (GLsizeiptr)ulVertexBytes, d_xVertex);
    GLI_g_stGL.p_fn_BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)p_stHw->ulIndexOffset, (GLsizeiptr)ulIndexBytes,
                                  p_stElement->d_uwIndex);
    GLI_g_stGL.p_fn_BindBuffer(GL_COPY_WRITE_BUFFER, 0);
    free(d_xVertex);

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

__declspec(dllexport) void __cdecl GLI_DRV_vFreeElement(GLI_tdxHandleToHwElement hElement)
{
    if ( hElement == NULL )
    {
        return;
    }
    if ( hElement->lChunk >= 0 && hElement->lChunk < gs_lNbChunks && gs_a_stChunk[hElement->lChunk].uiBuffer != 0 )
    {
        GLI_fn_vHwGiveRange(&gs_a_stChunk[hElement->lChunk].stFree, hElement->ulOffset, hElement->ulSize);
        gs_lNbElements--;
        gs_lNbVertices -= hElement->lNbVertices;
        gs_lNbTriangles -= hElement->lNbIndices / 3;
    }
    free(hElement);
}

/* the material table and the scene's lights: not read (the draws take the PC branch's
   material selection and the object's lights), as in the Vulkan driver */
__declspec(dllexport) void __cdecl GLI_DRV_vSetMaterial(long lIndex, const GLI_tdstHwMaterial *p_stMaterial)
{
    (void)lIndex;
    (void)p_stMaterial;
}

__declspec(dllexport) void __cdecl GLI_DRV_vFreeMaterials(void)
{
}

__declspec(dllexport) void __cdecl GLI_DRV_vSetCamera(const GLI_tdstHwCamera *p_stCamera)
{
    if ( p_stCamera != NULL )
    {
        gs_stCamera = *p_stCamera;
        GLI_fn_vSetShadowView(gs_stCamera.stShadow.a16_xValue);
        GLI_fn_vSetPointShadows(&gs_stCamera.a_a4_xPointShadow[0][0], gs_stCamera.a_xPointShadowNear);
    }
}

__declspec(dllexport) void __cdecl GLI_DRV_vSetLights(long lNbLights, const GLI_tdstHwLight *d_stLight)
{
    (void)lNbLights;
    (void)d_stLight;
}

__declspec(dllexport) void __cdecl GLI_DRV_vSetObjectMatrix(const GLI_tdstHwObject *p_stObject)
{
    if ( p_stObject != NULL )
    {
        gs_stObject = *p_stObject;
    }
}

__declspec(dllexport) void __cdecl GLI_DRV_vSetObjectLights(long lNbLights, const GLI_tdstHwObjectLight *d_stLight)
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
    uint64_t ulBytes;
    GLuint uiEndBuffer = 0;
    GLintptr ulEndVertexOffset = 0;

    if ( hElement == NULL || !GLI_fn_bHwDrawable(lMaterial, p_stDraw)
         || hElement->lChunk < 0 || hElement->lChunk >= gs_lNbChunks || gs_a_stChunk[hElement->lChunk].uiBuffer == 0 )
    {
        return 0;
    }
    if ( hEnd != NULL )
    {
        /* the end element's vertices in the start's order (the engine checked their faces) */
        if ( hEnd->lChunk < 0 || hEnd->lChunk >= gs_lNbChunks || gs_a_stChunk[hEnd->lChunk].uiBuffer == 0
             || hEnd->lNbVertices != hElement->lNbVertices )
        {
            return 0;
        }
        uiEndBuffer = gs_a_stChunk[hEnd->lChunk].uiBuffer;
        ulEndVertexOffset = (GLintptr)hEnd->ulOffset;
    }
    ulBytes = GLI_fn_ulHwDrawDataBytes(p_stDraw, gs_lNbObjectLights);
    if ( ulBytes > sizeof(gs_a_ulDrawData) )
    {
        return 0;
    }
    GLI_fn_vHwBuildDrawData((GLI_tdstHwDrawData *)gs_a_ulDrawData, &gs_stCamera, &gs_stObject, gs_a_stObjectLight,
                            gs_lNbObjectLights, p_stDraw);
    if ( hEnd != NULL )
    {
        memcpy(&((GLI_tdstHwDrawData *)gs_a_ulDrawData)->a4_ulLights[3], &xRatio, sizeof(float));
    }
    return GLI_fn_bDrawHwElement(gs_a_stChunk[hElement->lChunk].uiBuffer, (GLintptr)hElement->ulOffset,
                                 (GLintptr)hElement->ulIndexOffset, hElement->lNbIndices,
                                 uiEndBuffer, ulEndVertexOffset, gs_a_ulDrawData,
                                 (GLsizeiptr)ulBytes, (GLsizeiptr)sizeof(GLI_tdstHwDrawData), p_stDraw->lCull,
                                 gs_stCamera.a4_xClipWindow,
                                 hElement->a4_xSphere, (gs_stObject.ulFlags & GLI_C_ulHwObjectCastsShadow) != 0);
}

__declspec(dllexport) long __cdecl GLI_DRV_xSendElementIndexedTriangles(GLI_tdxHandleToHwElement hElement, long lMaterial,
                                                                         const GLI_tdstHwDraw *p_stDraw)
{
    return fn_bSendElement(hElement, NULL, 0.0f, lMaterial, p_stDraw);
}

/* a morph's element: hStart's points and normals moved towards hEnd's by xRatio (hwdrv_st.h) */
__declspec(dllexport) long __cdecl GLI_DRV_xSendElementMorphTriangles(GLI_tdxHandleToHwElement hStart,
                                                                       GLI_tdxHandleToHwElement hEnd, MTH_tdxReal xRatio,
                                                                       long lMaterial, const GLI_tdstHwDraw *p_stDraw)
{
    return fn_bSendElement(hStart, hEnd, xRatio, lMaterial, p_stDraw);
}
