/*
 ----------------------------------------------------------------------------------------
  GLI_HwShared.h : what the hardware branches of the renderer modules without Direct3D share
  (hw_shared.c): the vertices of a resident element as the shaders read them, and the free
  ranges of a buffer holding many elements. Device-independent: the OpenGL and Vulkan
  drivers compile the same file, so both make the same vertices.
 ----------------------------------------------------------------------------------------
 */
#ifndef GLI_HWSHARED_H
#define GLI_HWSHARED_H

#include <stdint.h>

#include "GLI/hwdrv_st.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* a vertex of a resident element: position, normal, UV, tangent (xyz, w: handedness), and
   the object's point it was made from (32 bits), GLI_C_ulHwVertexBytes */
#define GLI_C_lHwVertexWords        13
#define GLI_C_ulHwVertexBytes       52u

/* the free ranges a buffer lists at most */
#define GLI_C_lHwMaxFreeRanges      4096

/* a free range of a buffer */
typedef struct GLI_tdstHwRange_
{
    uint64_t        ulOffset;
    uint64_t        ulSize;
} GLI_tdstHwRange;

/* the free ranges of a buffer, sorted by offset */
typedef struct GLI_tdstHwRanges_
{
    long            lNbFree;
    GLI_tdstHwRange *d_stFree;      /* GLI_C_lHwMaxFreeRanges */
} GLI_tdstHwRanges;

/* the list of a buffer of ulSize bytes, all free; 0 when out of memory */
long __cdecl GLI_fn_bHwInitRanges(GLI_tdstHwRanges *p_stRanges, uint64_t ulSize);
void __cdecl GLI_fn_vHwCloseRanges(GLI_tdstHwRanges *p_stRanges);
/* a range, first fit; 0 when there is none that large */
long __cdecl GLI_fn_bHwTakeRange(GLI_tdstHwRanges *p_stRanges, uint64_t ulSize, uint64_t *p_ulOffset);
/* a range given back, joined to its neighbours */
void __cdecl GLI_fn_vHwGiveRange(GLI_tdstHwRanges *p_stRanges, uint64_t ulOffset, uint64_t ulSize);

/* the element's vertices (GLI_C_lHwVertexWords each): normals (the object's, else the
   faces' sum), tangents from the faces' UV derivatives, orthogonal to the normal */
void __cdecl GLI_fn_vHwBuildVertices(const GLI_tdstHwElementDesc *p_stElement, float *d_xVertex);

/* ---- the drawn actors' shadow map (GLI_HwShadow.glsl) ------------------------------- */

#define GLI_C_lHwShadowMapSize      2048    /* texels a side: 2 cm over the engine's 40 m */
#define GLI_C_lHwNbShadowRects      8       /* squares where the casters' shadows can fall */

/* the points' bounding sphere (object space): the centre of their box, the farthest point's
   distance; the casters' squares on the map are made from it */
void __cdecl GLI_fn_vHwBoundingSphere(const GLI_tdstHwElementDesc *p_stElement, float *a4_xSphere);
/* the shadow view's centre moved to whole texels: still casters keep their texels */
void __cdecl GLI_fn_vHwSnapShadowView(float *a16_xShadow);

/* a moving light's shadow map: its cube face's (0 to 5: +x, -x, +y, -y, +z, -z, GL's order)
   world to clip matrix, a quarter turn wide, about the light (world position, far radius) */
#define GLI_C_xHwPointShadowNear    0.05f
void __cdecl GLI_fn_vHwPointShadowFace(const float *a4_xLight, long lFace, float *a16_xOut);
/* the cube faces (bit n: face n) a draw's bounding sphere (object space, through its object
   matrix) may show in, within the light's far radius; 0: none */
unsigned long __cdecl GLI_fn_ulHwSphereLightFaces(const float *a16_xObject, const float *a4_xSphere, const float *a4_xLight);
/* a caster's square on the map (x min, y min, x max, y max in the view): its bounding sphere
   through its object matrix and the view, widened by the shaders' search and filter; joined
   with a square it meets, or with the last when all are taken. The new count */
long __cdecl GLI_fn_lHwAddShadowRect(float a_a4_xRect[GLI_C_lHwNbShadowRects][4], long lNbRects,
                                     const float *a16_xObject, const float *a4_xSphere, const float *a16_xShadow);

/* ---- a draw's data, as the element shaders read it (GLI_HwLight.glsl) --------------- */

/* a light of the per-draw data (GLI_HwLight.glsl: GLI_tdstHwLightData) */
typedef struct GLI_tdstHwLightData_
{
    float           a4_xColor[4];
    float           a4_xVector[4];      /* axis or object space position, near^2 */
    float           a4_xCameraOrigin[4];/* camera space position, far^2 */
    float           a4_xFactors[4];     /* span, largest scale */
    uint32_t        a4_ulKind[4];       /* kind, channels, flags (ray tracing), counted pair + 1 */
} GLI_tdstHwLightData;

/* the per-draw data (GLI_HwLight.glsl: GLI_tdstHwDrawData) before the points' colours */
typedef struct GLI_tdstHwDrawData_
{
    float           a16_xObject[16];
    float           a16_xView[16];
    float           a16_xProjection[16];
    float           a4_xParams[4];      /* depth offset, near plane depth, the short rays' length (AO, bounce; 0:
                                           none), the rays (ray tracing) */
    float           a4_xUV[4];          /* added, scale */
    float           a4_xColorsMul[4];   /* the element's colour terms */
    float           a4_xColorsAdd[4];
    float           a4_xTexture[4];     /* the bound texture's mean colour (ray tracing) */
    float           a4_xFog[4];         /* the fog ramp: offset, slope, end, the far alpha's bits */
    uint32_t        a4_ulFlags[4];      /* fog per point, alpha per point, start colours, CPU terms */
    uint32_t        a4_ulLights[4];     /* the lights' count, their first word after the header; the
                                           driver's own (GL: the points' first word in the buffer); a
                                           morph's ratio's bits (0: not a morph) */
} GLI_tdstHwDrawData;
/* per point after it: packed colour, fog, start colour (4 x 16 bits); then the object's lights */
#define GLI_C_lHwPointWords         4

/* whether a draw can be drawn by the element shaders (else the PC branch draws it): the
   material of the states, the CPU's colours per point, not the driver's z-sorted list */
long __cdecl GLI_fn_bHwDrawable(long lMaterial, const GLI_tdstHwDraw *p_stDraw);
/* the bytes of a draw's data with its points and lights */
uint64_t __cdecl GLI_fn_ulHwDrawDataBytes(const GLI_tdstHwDraw *p_stDraw, long lNbLights);
/* a draw's data (GLI_fn_ulHwDrawDataBytes at p_stData): the header, the points, the lights;
   what only ray tracing reads (the rays, the texture's mean, the lights' flags and pairs) 0 */
void __cdecl GLI_fn_vHwBuildDrawData(GLI_tdstHwDrawData *p_stData, const GLI_tdstHwCamera *p_stCamera,
                                     const GLI_tdstHwObject *p_stObject, const GLI_tdstHwObjectLight *d_stLight,
                                     long lNbLights, const GLI_tdstHwDraw *p_stDraw);
/* the light i of a draw's data */
#define GLI_M_p_stHwDrawLight(p_stData, i) \
    ((GLI_tdstHwLightData *)((uint32_t *)((p_stData) + 1) + (p_stData)->a4_ulLights[1]) + (i))

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* GLI_HWSHARED_H */
