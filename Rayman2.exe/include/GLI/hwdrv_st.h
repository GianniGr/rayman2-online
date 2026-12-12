#ifndef GLI_HWDRV_ST_H
#define GLI_HWDRV_ST_H
/*
 =======================================================================================
  Name        : hwdrv_st.h
  Description : The hardware transform-and-lighting entry points of a renderer driver,
                beside the 42 GLI_DRV_* entry points of the PC branch (docs/PLAN.md
                "Vulkan renderer", "VK1 shape"): the data the engine hands to them.

  The counterpart of the original engine structure's console branch, where the GLI draw
  sends matrices, lights and materials to the graphics chip and each indexed-triangle
  element is converted at load into a platform element. Here the branch is chosen at run
  time: a driver offers it by answering the driver information "Hardware" with
  GLI_C_lHardwareVersion and exporting every entry point below; GLI_fnl_InitDll then binds
  them all, or none (GLI/GLI_hwdrv.c). Shared by the engine and the driver modules.

  Entry points (each __cdecl, exported under its own name):
    GLI_tdxHandleToHwElement GLI_DRV_xLoadElementIndexedTriangles(const GLI_tdstHwElementDesc *)
        a resident element (vertex and index buffers) from level load to level free;
        NULL when the driver cannot make it (the PC branch draws it)
    void GLI_DRV_vFreeElement(GLI_tdxHandleToHwElement)
    void GLI_DRV_vSetMaterial(long lIndex, const GLI_tdstHwMaterial *)
        an entry of the level's material table, set again when it changes
    void GLI_DRV_vFreeMaterials(void)
    void GLI_DRV_vSetCamera(const GLI_tdstHwCamera *)
    void GLI_DRV_vSetLights(long lNbLights, const GLI_tdstHwLight *)
        the frame's light buffer: every light of the frame
    void GLI_DRV_vSetObjectMatrix(const GLI_tdstHwObject *)
        the scene list entry of the next elements' object
    void GLI_DRV_vSetObjectLights(long lNbLights, const GLI_tdstHwObjectLight *d_stLight)
        the lights the driver computes for the next elements' object (at most
        GLI_C_lHwMaxObjectLights, every light of the viewport's list), with the terms the PC light pipeline computes per object
    long GLI_DRV_xSendElementIndexedTriangles(GLI_tdxHandleToHwElement, long lMaterial,
                                              const GLI_tdstHwDraw *)
        one element of the current object, with its material table index (GLI_C_lHwMaterialOfStates:
        the device states the PC branch's material selection set) and what the CPU computed for
        it (NULL: nothing); 0 when the driver does not draw it (the PC branch draws it)

  Optional entry points (bound when the driver exports them; without one the PC branch draws
  what it would have drawn):
    long GLI_DRV_xSendElementMorphTriangles(GLI_tdxHandleToHwElement hStart,
                                            GLI_tdxHandleToHwElement hEnd, MTH_tdxReal xRatio,
                                            long lMaterial, const GLI_tdstHwDraw *)
        one element of a morphed object (MOR): hStart's vertices moved towards the same
        vertices of hEnd by xRatio (positions and normals), with hStart's UVs; otherwise as
        GLI_DRV_xSendElementIndexedTriangles (the console morph builds its display list from
        the two sources' lists in the same way)
 =======================================================================================
 */

#include "MTH/MTH_types.h"
#include "GEO/color.h"

/* The interface version a driver answers in "Hardware" (a long); a driver answering
   another one is bound without the hardware branch */
#define GLI_C_lHardwareVersion      7

/* A resident element of the driver (GLI_DRV_xLoadElementIndexedTriangles); NULL: none */
typedef struct GLI_tdstHwElement_ *GLI_tdxHandleToHwElement;

/* A 4x4 matrix in Vulkan's layout: column after column, the matrix multiplies a column
   vector on its right */
typedef struct GLI_tdstHwMatrix_
{
    MTH_tdxReal a16_xValue[16];
} GLI_tdstHwMatrix;

/* An element to make resident: its vertices whole (one per point and UV pair) and its
   triangles. The driver keeps no pointer into it after the call. */
typedef struct GLI_tdstHwElementDesc_
{
    long                    lNbVertices;
    const MTH_tdxReal       *d_xPosition;   /* 3 per vertex, object space */
    const MTH_tdxReal       *d_xNormal;     /* 3 per vertex; NULL when the object has none */
    const MTH_tdxReal       *d_xUV;         /* 2 per vertex */
    long                    lNbTriangles;
    const unsigned short    *d_uwIndex;     /* 3 per triangle */
    const unsigned short    *d_uwPoint;     /* the object's point of each vertex */
} GLI_tdstHwElementDesc;

/* No normal or height map in a material table entry */
#define GLI_C_lHwNoMap              (-1)

/* An entry of the level's material table: the material's state at the time of the call
   (animated textures and scrolling UVs set the entry again when they change) */
typedef struct GLI_tdstHwMaterial_
{
    unsigned long           ulMaterialType; /* GLI_tdstMaterial's ulMaterialType */
    GEO_tdstColor           stAmbient;
    GEO_tdstColor           stDiffuse;
    GEO_tdstColor           stSpecular;
    GEO_tdstColor           stColor;
    long                    lSpecularExponent;
    struct GLI_tdstTexture_ *p_stTexture;   /* the texture shown now; NULL: untextured */
    MTH_tdxReal             xAddU;          /* UV offset shown now */
    MTH_tdxReal             xAddV;
    long                    lNormalMap;     /* GLI_C_lHwNoMap until maps are loaded */
    long                    lHeightMap;
} GLI_tdstHwMaterial;

/* The moving lights that cast shadows by a map of their own (the moving lights nearest the
   camera, numbered from 0 in their class slots: GLI_M_ulHwClassMoving) */
#define GLI_C_lHwNbPointShadows     2

/* The camera: view and projection explicitly, the projection's jitter offset apart */
typedef struct GLI_tdstHwCamera_
{
    GLI_tdstHwMatrix        stView;
    GLI_tdstHwMatrix        stProjection;
    MTH_tdxReal             a2_xJitter[2];  /* in pixels */
    MTH_tdxReal             xNear;          /* camera space depth of the near clipping plane */
    MTH_tdxReal             a4_xClipWindow[4]; /* left, right, top, bottom, in pixels */
    GLI_tdstHwMatrix        stShadow;       /* world to the drawn actors' shadow map (SHW/ShwLevel.h):
                                               x, y in [-1, 1], depth in [0, 1] downwards; all 0: none */
    MTH_tdxReal             a_a4_xPointShadow[GLI_C_lHwNbPointShadows][4];
                                            /* the moving lights that cast shadows (SCT/Specif/SectMov.c),
                                               the first ones: world position, far radius; far 0: none */
    MTH_tdxReal             a_xPointShadowNear[GLI_C_lHwNbPointShadows]; /* their near radius */
} GLI_tdstHwCamera;

/* A light of the frame's light buffer: the parameters of the PC light pipeline's
   formulas (GLI_tdstLight) */
typedef struct GLI_tdstHwLight_
{
    long                    lTypeOfLight;
    MTH_tdxReal             xFar;
    MTH_tdxReal             xNear;
    MTH_tdxReal             xLittleAlpha;
    MTH_tdxReal             xBigAlpha;
    MTH_tdxReal             xLittleTangent;
    MTH_tdxReal             xBigTangent;
    GLI_tdstHwMatrix        stMatrix;       /* the light's position and direction, world space */
    GEO_tdstColor           stColor;
    GEO_tdstColor           stBackgroundColor;
    MTH3D_tdstVector        stInterMinPos;
    MTH3D_tdstVector        stExterMinPos;
    MTH3D_tdstVector        stInterMaxPos;
    MTH3D_tdstVector        stExterMaxPos;
    MTH3D_tdstVector        stCenterBox;
    MTH_tdxReal             xRadius;
    MTH_tdxReal             xIntensityMin;
    MTH_tdxReal             xIntensityMax;
    unsigned char           ucIsAlpha;
    unsigned char           bIsPainting;
} GLI_tdstHwLight;

/* The kinds of an object's light, the PC light pipeline's formulas per point
   (GLI/pc_light_pipeline.c) */
#define GLI_C_lHwLightParallel          1   /* subtracts colour * (normal . axis) where negative */
#define GLI_C_lHwLightSpherical         2   /* facing points, by the object space distance */
#define GLI_C_lHwLightSphericalScaled   3   /* facing points, by the camera space distance (an object
                                               matrix whose largest scale is not near 1) */
#define GLI_C_lHwLightPainting          4   /* every point, by the camera space distance */
#define GLI_C_lHwMaxObjectLights        300 /* C_lMaxLightInViewport (GLI/misc_trivial.h) */

/* A light of an object as its formula reads it: lChannels the light's ucIsAlpha (0 RGBA,
   1 alpha, 2 RGB), stVector the parallel light's axis against the object's normals or the
   spherical light's position in object space, xSpan 1 / (far^2 - near^2) (times the
   largest scale for the scaled kind; 1 when they are equal) */
typedef struct GLI_tdstHwObjectLight_
{
    long                    lKind;          /* GLI_C_lHwLight* */
    long                    lChannels;
    GEO_tdstColor           stColor;
    MTH3D_tdstVector        stVector;
    MTH3D_tdstVector        stCameraOrigin; /* the light's position, camera space */
    MTH_tdxReal             xNear2;
    MTH_tdxReal             xFar2;
    MTH_tdxReal             xSpan;
    MTH_tdxReal             xMaxScale;      /* the object matrix's largest scale */
    unsigned long           ulClassSlot;    /* GLI_M_ulHwClassSlot, 0: none */
} GLI_tdstHwObjectLight;

/* A light's slot for the shadow class the driver measures (ray-traced shadows): the same
   light keeps it within a level (SECT_fn_ulLightClassSlot), lLevel tells the levels apart.
   The driver casts the light's shadow rays, counts how many the drawn world stops and,
   once it has counted enough, shadows the light, or leaves it unshadowed as a fill light
   (placed behind what it lights) when most are stopped. */
#define GLI_C_lHwMaxClassSlots          4096
#define GLI_M_ulHwClassSlot(lLevel, lSlot) ((((unsigned long)(lLevel) & 0xFFFFul) << 16) | ((unsigned long)(lSlot) + 1ul))
/* The slot of a light that a moving actor gives (SCT/Specif/SectMov.c), with its number among
   the moving lights: no class measured, it always casts its shadows, and its rays stop at its
   near radius, the actor's own model being inside (a light source does not shadow its own
   light); the first GLI_C_lHwNbPointShadows have a shadow map of their own */
#define GLI_M_ulHwClassMoving(lIndex)   ((((unsigned long)(lIndex) & 0xFFFFul) << 16) | 0xFFFFul)
#define GLI_M_bHwClassMoving(ulSlot)    (((ulSlot) & 0xFFFFul) == 0xFFFFul)
#define GLI_M_lHwClassMovingIndex(ulSlot) ((long)(((ulSlot) >> 16) & 0xFFFFul))

/* The object is visible in the frame's view (an entry may be sent only for reflections
   and shadows) */
#define GLI_C_ulHwObjectVisible     0x00000001ul
/* The object is a drawn actor's and casts the actors' shadow (SHW/ShwLevel.h, level 2) */
#define GLI_C_ulHwObjectCastsShadow 0x00000002ul

/* A scene list entry: every object of the active sectors, visible or not */
typedef struct GLI_tdstHwObject_
{
    unsigned long           ulObjectId;     /* stable over the object's life */
    unsigned long           ulFlags;        /* GLI_C_ulHwObject* */
    GLI_tdstHwMatrix        stMatrix;       /* object to world */
    GLI_tdstHwMatrix        stPreviousMatrix; /* the previous frame's, for motion vectors */
} GLI_tdstHwObject;

/* The element is drawn with the device states set by the PC branch's material selection,
   not with a material table entry */
#define GLI_C_lHwMaterialOfStates   (-1)

/* Faces culled by their screen winding (the PC branch's two backface tests) */
#define GLI_C_lHwCullNone           0
#define GLI_C_lHwCullNegative       1   /* screen cross product below 0 */
#define GLI_C_lHwCullPositive       2   /* screen cross product above 0 */

/* The CPU's packed colours hold terms the driver's lighting does not compute yet (spot and
   box lights, the water depth colour, the sinus
   effect's colours): the driver draws the CPU's colours */
#define GLI_C_ulHwDrawLightsOnCPU   0x00000001ul
/* What the CPU computed for an element's draw: per point of the object its packed colour
   and its fog (the PC branch's vertex colour and specular), the UV scrolling and scaling of
   the current texture, the face culling and the offset of the screen depth (1/z); and what
   the driver's lighting starts from: the points' start colour (the object's RLI) and the
   element's colour terms (colour * stColorsMul + stColorsAdd, the PC branch's pack) */
typedef struct GLI_tdstHwDraw_
{
    long                    lNbPoints;
    const void              *p_vColor;      /* 32-bit packed colours, lColorStride bytes apart */
    long                    lColorStride;
    const void              *p_vFog;        /* 32-bit, lFogStride bytes apart; NULL: no fog */
    long                    lFogStride;
    MTH_tdxReal             a2_xAddUV[2];
    MTH_tdxReal             a2_xScaleUV[2];
    long                    lCull;          /* GLI_C_lHwCull* */
    MTH_tdxReal             xDepthOffset;   /* added to 1/z */
    const short             *d_wStartColor; /* 4 per point (RGBA, 1/256 units); NULL: 0 */
    GEO_tdstColor           stColorsMul;
    GEO_tdstColor           stColorsAdd;
    long                    bAlphaPerPoint; /* alpha from the points' colours, else from stColorsAdd */
    unsigned long           ulFlags;        /* GLI_C_ulHwDraw* */
} GLI_tdstHwDraw;

#endif /* GLI_HWDRV_ST_H */
