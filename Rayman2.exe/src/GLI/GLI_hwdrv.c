/*
 =======================================================================================
  Name        : GLI_hwdrv.c
  Description : The hardware transform-and-lighting branch of GLI: binding
                the entry points of a driver that offers it (GLI/hwdrv_st.h)

  The original engine structure draws objects in one of two forms chosen at compile time:
  the PC branch transforms and lights every vertex on the CPU and hands screen vertices to
  the driver; the console branch sends matrices, lights and materials to the graphics chip
  and draws elements converted at load. Here both forms are in the exe and the bound
  driver chooses: its table (GLI/Specif/GLI_Drivers.h) has the hardware entry points or not
  (docs/PLAN.md "Vulkan renderer").
 =======================================================================================
 */

#include "cpa_std.h"
#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "GLI/GLI_hwdrv.h"
#ifdef RAYMAN2_WIDE_LEVELS
#include "GLI/GLI_BigGlobals.h"
#include "GLI/GLI_Defn.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI.h"
#include "GLI/Camera.h"
#include "GLI/watrplan.h"
#include "GLI/light_st.h"
#include "GLI/GLD.h"
#include "GLI/light.h"
#include "POS.h"
#include "GLI/matstack.h"
#include "SPO.h"
#include "SCT/SctScene.h"
#endif /* RAYMAN2_WIDE_LEVELS */

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_timer.h>

GLI_tdxHandleToHwElement (__cdecl *GLI_DRV_g_xLoadElementIndexedTriangles)(const GLI_tdstHwElementDesc *p_stElement);
void (__cdecl *GLI_DRV_g_vFreeElement)(GLI_tdxHandleToHwElement hElement);
void (__cdecl *GLI_DRV_g_vSetMaterial)(long lIndex, const GLI_tdstHwMaterial *p_stMaterial);
void (__cdecl *GLI_DRV_g_vFreeMaterials)(void);
void (__cdecl *GLI_DRV_g_vSetCamera)(const GLI_tdstHwCamera *p_stCamera);
void (__cdecl *GLI_DRV_g_vSetLights)(long lNbLights, const GLI_tdstHwLight *d_stLight);
void (__cdecl *GLI_DRV_g_vSetObjectMatrix)(const GLI_tdstHwObject *p_stObject);
void (__cdecl *GLI_DRV_g_vSetObjectLights)(long lNbLights, const GLI_tdstHwObjectLight *d_stLight);
long (__cdecl *GLI_DRV_g_xSendElementIndexedTriangles)(GLI_tdxHandleToHwElement hElement, long lMaterial,
                                                     const GLI_tdstHwDraw *p_stDraw);
/* optional (hwdrv_st.h): NULL when the driver does not have it */
long (__cdecl *GLI_DRV_g_xSendElementMorphTriangles)(GLI_tdxHandleToHwElement hStart, GLI_tdxHandleToHwElement hEnd,
                                                   MTH_tdxReal xRatio, long lMaterial, const GLI_tdstHwDraw *p_stDraw);

static long GLI_gs_lHardwareDriver = 0;

void GLI_fn_vBindHardwareDriver(const struct GLI_tdstDriver_ *p_stDriver)
{
    GLI_DRV_g_xLoadElementIndexedTriangles = p_stDriver->xLoadElementIndexedTriangles;
    GLI_DRV_g_vFreeElement = p_stDriver->vFreeElement;
    GLI_DRV_g_vSetMaterial = p_stDriver->vSetMaterial;
    GLI_DRV_g_vFreeMaterials = p_stDriver->vFreeMaterials;
    GLI_DRV_g_vSetCamera = p_stDriver->vSetCamera;
    GLI_DRV_g_vSetLights = p_stDriver->vSetLights;
    GLI_DRV_g_vSetObjectMatrix = p_stDriver->vSetObjectMatrix;
    GLI_DRV_g_vSetObjectLights = p_stDriver->vSetObjectLights;
    GLI_DRV_g_xSendElementIndexedTriangles = p_stDriver->xSendElementIndexedTriangles;
    GLI_DRV_g_xSendElementMorphTriangles = p_stDriver->xSendElementMorphTriangles;
    GLI_gs_lHardwareDriver = (p_stDriver->xSendElementIndexedTriangles != NULL);
    if ( GLI_gs_lHardwareDriver )
        SDL_Log("GLI: hardware branch bound");
}

long GLI_fn_lIsHardwareDriver(void)
{
    return GLI_gs_lHardwareDriver;
}

#ifdef RAYMAN2_WIDE_LEVELS
/*----------------------------------------------------------------------------------------*/
/* The elements' GPU twins                                                                 */
/*----------------------------------------------------------------------------------------*/
/* The console branch converts each indexed-triangle element at load into its platform
   element; here the wide loaders hand each geometric object to GLI once its points, normals
   and elements are built, and the driver makes the element resident. The retail element
   has no field for it (on x86 the relocated load keeps the retail layout), so the twins are
   kept beside the elements: element -> GPU element, with the element's source address in the
   image for freeing them with its block. */

typedef struct GLI_tdstHwTwin_
{
    void                     *p_vElement;   /* NULL: free slot; GLI_C_p_vHwTwinRemoved: removed */
    GEO_tdstGeometricObject  *p_stObject;   /* the element's object, to make the twin again */
    SNA_tdxWideAddress       xSource;
    GLI_tdxHandleToHwElement hHwElement;    /* NULL between a release and the reload */
} GLI_tdstHwTwin;

#define GLI_C_p_vHwTwinRemoved  ((void *)&GLI_gs_ulTwinCount)
#define GLI_C_ulHwTwinMinSize   1024ul
#define GLI_C_lHwMaxVertices    65536l      /* the elements' indices are 16 bits */

static GLI_tdstHwTwin *GLI_gs_d_stTwin = NULL;
static unsigned long  GLI_gs_ulTwinSize = 0;    /* a power of two */
static unsigned long  GLI_gs_ulTwinCount = 0;   /* twins */
static unsigned long  GLI_gs_ulTwinUsed = 0;    /* twins and removed slots */

/* a free slot of an element's vertex map (all bits set; unsigned long is 64 bits wide on the
   64-bit Linux targets, 32 on Windows) */
#define GLI_C_ulHwMapFree   (~0ul)

static unsigned long GLI_fn_ulHashPointer(void *p_vElement)
{
    size_t ulValue = (size_t)p_vElement;

    return (unsigned long)(((ulValue >> 4) ^ (ulValue >> 20)) * 2654435761u);
}

/* the slot of an element, or the free slot where it goes */
static GLI_tdstHwTwin *GLI_fn_p_stTwinSlot(void *p_vElement)
{
    unsigned long ulMask = GLI_gs_ulTwinSize - 1;
    unsigned long ulSlot = GLI_fn_ulHashPointer(p_vElement) & ulMask;
    GLI_tdstHwTwin *p_stRemoved = NULL;

    for ( ;; ulSlot = (ulSlot + 1) & ulMask )
    {
        GLI_tdstHwTwin *p_stSlot = &GLI_gs_d_stTwin[ulSlot];

        if ( p_stSlot->p_vElement == p_vElement )
            return p_stSlot;
        if ( p_stSlot->p_vElement == NULL )
            return p_stRemoved != NULL ? p_stRemoved : p_stSlot;
        if ( p_stSlot->p_vElement == GLI_C_p_vHwTwinRemoved && p_stRemoved == NULL )
            p_stRemoved = p_stSlot;
    }
}

/* room for one more twin (the table at most half used) */
static long GLI_fn_bTwinRoom(void)
{
    GLI_tdstHwTwin *d_stOld = GLI_gs_d_stTwin;
    unsigned long ulOldSize = GLI_gs_ulTwinSize;
    unsigned long ulSize = GLI_C_ulHwTwinMinSize;
    unsigned long ulSlot;

    if ( (GLI_gs_ulTwinUsed + 1) * 2 <= GLI_gs_ulTwinSize )
        return 1;
    while ( ulSize < (GLI_gs_ulTwinCount + 1) * 4 )
        ulSize *= 2;
    GLI_gs_d_stTwin = (GLI_tdstHwTwin *)calloc(ulSize, sizeof(GLI_tdstHwTwin));
    if ( GLI_gs_d_stTwin == NULL )
    {
        GLI_gs_d_stTwin = d_stOld;
        return 0;
    }
    GLI_gs_ulTwinSize = ulSize;
    GLI_gs_ulTwinUsed = GLI_gs_ulTwinCount;
    for ( ulSlot = 0 ; ulSlot < ulOldSize ; ulSlot++ )
    {
        if ( d_stOld[ulSlot].p_vElement != NULL && d_stOld[ulSlot].p_vElement != GLI_C_p_vHwTwinRemoved )
            *GLI_fn_p_stTwinSlot(d_stOld[ulSlot].p_vElement) = d_stOld[ulSlot];
    }
    free(d_stOld);
    return 1;
}

/*----------------------------------------------------------------------------------------*/
/* The frame's morphed objects                                                            */
/*----------------------------------------------------------------------------------------*/
/* A morph copy (MOR_fn_xCopyGeometricObjectForMorph) gets its points again every frame and
   has no twin of its own; the console morph builds its display list from the two sources'
   lists, and the hardware branch likewise draws it from the sources' twins with the ratio. */

typedef struct GLI_tdstHwMorph_
{
    GEO_tdstGeometricObject *p_stMorph;
    GEO_tdstGeometricObject *p_stStart;
    GEO_tdstGeometricObject *p_stEnd;
    MTH_tdxReal             xRatio;
    long                    bWaiting;   /* at its end: the copy is not made again */
} GLI_tdstHwMorph;

#define GLI_C_lHwMaxMorphs  256l    /* the morph tasks (MOR_C_NbMorphTasks) by their levels of detail */

static GLI_tdstHwMorph GLI_gs_a_stHwMorph[GLI_C_lHwMaxMorphs];
static long GLI_gs_lHwNbMorphs = 0;

void GLI_fn_vHwClearMorphs(void)
{
    GLI_gs_lHwNbMorphs = 0;
}

void GLI_fn_vHwSetMorph(GEO_tdstGeometricObject *p_stMorph, GEO_tdstGeometricObject *p_stStart,
                        GEO_tdstGeometricObject *p_stEnd, MTH_tdxReal xRatio, long bWaiting)
{
    GLI_tdstHwMorph *p_stEntry;

    if ( GLI_gs_lHwNbMorphs == GLI_C_lHwMaxMorphs || p_stMorph == NULL || p_stStart == NULL || p_stEnd == NULL )
        return;
    p_stEntry = &GLI_gs_a_stHwMorph[GLI_gs_lHwNbMorphs++];
    p_stEntry->p_stMorph = p_stMorph;
    p_stEntry->p_stStart = p_stStart;
    p_stEntry->p_stEnd = p_stEnd;
    p_stEntry->xRatio = xRatio;
    p_stEntry->bWaiting = bWaiting;
}

/* two elements whose twins have the same vertices in the same order (GLI_fn_hLoadHwElement:
   the faces' points and UV indices), and with bUV the same UVs */
static long GLI_fn_bHwSameElement(GEO_tdstElementIndexedTriangles *p_stA, GEO_tdstElementIndexedTriangles *p_stB, long bUV)
{
    if ( p_stA->xNbFaces != p_stB->xNbFaces || p_stA->xNbElementUV != p_stB->xNbElementUV
         || p_stA->d_stListOfFacesTripled == NULL || p_stB->d_stListOfFacesTripled == NULL
         || memcmp(p_stA->d_stListOfFacesTripled, p_stB->d_stListOfFacesTripled,
                   (size_t)p_stA->xNbFaces * sizeof(p_stA->d_stListOfFacesTripled[0])) != 0 )
        return 0;
    if ( p_stA->xNbElementUV <= 0 )
        return 1;
    if ( p_stA->d_stListOfFacesTripledIndexUV == NULL || p_stB->d_stListOfFacesTripledIndexUV == NULL
         || memcmp(p_stA->d_stListOfFacesTripledIndexUV, p_stB->d_stListOfFacesTripledIndexUV,
                   (size_t)p_stA->xNbFaces * sizeof(p_stA->d_stListOfFacesTripledIndexUV[0])) != 0 )
        return 0;
    return !bUV || (p_stA->d_stListOfElementUV != NULL && p_stB->d_stListOfElementUV != NULL
                    && memcmp(p_stA->d_stListOfElementUV, p_stB->d_stListOfElementUV,
                              (size_t)p_stA->xNbElementUV * sizeof(p_stA->d_stListOfElementUV[0])) == 0);
}

/* The two shapes of a morph may list their triangles' corners differently (the copy has the start's):
   then the end's own twin does not fit, and one of the end's points under the start's triangles is made */
typedef struct GLI_tdstHwMorphEnd_
{
    GEO_tdstElementIndexedTriangles *p_stStart;     /* NULL: free */
    GEO_tdstGeometricObject         *p_stEnd;
    SNA_tdxWideAddress              xStartSource;   /* gone with either one's block */
    SNA_tdxWideAddress              xEndSource;
    GLI_tdxHandleToHwElement        hHwElement;     /* NULL between a release and the next draw */
    long                            bRefused;
} GLI_tdstHwMorphEnd;

#define GLI_C_lHwMaxMorphEnds   64l

static GLI_tdstHwMorphEnd GLI_gs_a_stHwMorphEnd[GLI_C_lHwMaxMorphEnds];

static GLI_tdxHandleToHwElement GLI_fn_hLoadHwElement(GEO_tdstGeometricObject *p_stObject,
                                                       GEO_tdstElementIndexedTriangles *p_stElement);

static GLI_tdxHandleToHwElement GLI_fn_hHwMorphEnd(GEO_tdstElementIndexedTriangles *p_stStart, GEO_tdstGeometricObject *p_stEnd,
                                                    GEO_tdstElementIndexedTriangles *p_stEndElement)
{
    GLI_tdstHwMorphEnd *p_stEntry = NULL;
    long lEntry;

    for ( lEntry = 0 ; lEntry < GLI_C_lHwMaxMorphEnds ; lEntry++ )
    {
        GLI_tdstHwMorphEnd *p_stThis = &GLI_gs_a_stHwMorphEnd[lEntry];

        if ( p_stThis->p_stStart == p_stStart && p_stThis->p_stEnd == p_stEnd )
        {
            p_stEntry = p_stThis;
            break;
        }
        if ( p_stThis->p_stStart == NULL && p_stEntry == NULL )
            p_stEntry = p_stThis;
    }
    if ( p_stEntry == NULL )
        return NULL;
    if ( p_stEntry->p_stStart == NULL )
    {
        p_stEntry->p_stStart = p_stStart;
        p_stEntry->p_stEnd = p_stEnd;
        p_stEntry->xStartSource = GLI_fn_p_stTwinSlot(p_stStart)->xSource;
        p_stEntry->xEndSource = GLI_fn_p_stTwinSlot(p_stEndElement)->xSource;
        p_stEntry->hHwElement = NULL;
        p_stEntry->bRefused = 0;
    }
    if ( p_stEntry->hHwElement == NULL && !p_stEntry->bRefused )
    {
        p_stEntry->hHwElement = GLI_fn_hLoadHwElement(p_stEnd, p_stStart);
        p_stEntry->bRefused = p_stEntry->hHwElement == NULL;
    }
    return p_stEntry->hHwElement;
}

/* a morph copy's element: its start twin (NULL: the PC branch draws it), the end twin and
   the ratio. A waiting morph and one with an end of its own only for the scene feed (bScene): the
   original's draw has the copy's computed normals there, the twins' blended ones look a little different */
static GLI_tdxHandleToHwElement GLI_fn_hHwMorphElement(GEO_tdstGeometricObject *p_stObject, short sIndex, long bScene,
                                                       GLI_tdxHandleToHwElement *p_hEnd, MTH_tdxReal *p_xRatio)
{
    long lMorph;

    if ( GLI_DRV_g_xSendElementMorphTriangles == NULL )
        return NULL;
    for ( lMorph = 0 ; lMorph < GLI_gs_lHwNbMorphs ; lMorph++ )
    {
        GLI_tdstHwMorph *p_stEntry = &GLI_gs_a_stHwMorph[lMorph];
        GEO_tdstElementIndexedTriangles *p_stCopy, *p_stStart, *p_stEnd;
        GLI_tdxHandleToHwElement hStart, hEnd;

        if ( p_stEntry->p_stMorph != p_stObject )
            continue;
        if ( p_stEntry->bWaiting && !bScene )
            return NULL;
        if ( sIndex >= p_stEntry->p_stStart->xNbElements || sIndex >= p_stEntry->p_stEnd->xNbElements
             || p_stEntry->p_stStart->d_xListOfElementsTypes[sIndex] != GEO_C_xElementIndexedTriangles
             || p_stEntry->p_stEnd->d_xListOfElementsTypes[sIndex] != GEO_C_xElementIndexedTriangles )
            return NULL;
        p_stCopy = (GEO_tdstElementIndexedTriangles *)p_stObject->d_stListOfElements[sIndex];
        p_stStart = (GEO_tdstElementIndexedTriangles *)p_stEntry->p_stStart->d_stListOfElements[sIndex];
        p_stEnd = (GEO_tdstElementIndexedTriangles *)p_stEntry->p_stEnd->d_stListOfElements[sIndex];
        hStart = GLI_fn_hHwElement(p_stStart);
        hEnd = GLI_fn_hHwElement(p_stEnd);
        if ( hStart == NULL || hEnd == NULL || p_stCopy == NULL
             || !GLI_fn_bHwSameElement(p_stCopy, p_stStart, 1) )
            return NULL;
        if ( !GLI_fn_bHwSameElement(p_stEnd, p_stStart, 0) )
        {
            if ( !bScene )
                return NULL;
            hEnd = GLI_fn_hHwMorphEnd(p_stStart, p_stEntry->p_stEnd, p_stEnd);
            if ( hEnd == NULL )
                return NULL;
        }
        *p_hEnd = hEnd;
        *p_xRatio = p_stEntry->xRatio;
        return hStart;
    }
    return NULL;
}

GLI_tdxHandleToHwElement GLI_fn_hHwElement(void *p_vElement)
{
    GLI_tdstHwTwin *p_stSlot;

    if ( GLI_gs_ulTwinCount == 0 || p_vElement == NULL )
        return NULL;
    p_stSlot = GLI_fn_p_stTwinSlot(p_vElement);
    return p_stSlot->p_vElement == p_vElement ? p_stSlot->hHwElement : NULL;
}

GLI_tdxHandleToHwElement GLI_fn_hHwElementOfObject(GEO_tdstGeometricObject *p_stObject, short sIndex, long bScene,
                                                   GLI_tdxHandleToHwElement *p_hEnd, MTH_tdxReal *p_xRatio)
{
    GLI_tdxHandleToHwElement hHwElement = GLI_fn_hHwElement(p_stObject->d_stListOfElements[sIndex]);

    *p_hEnd = NULL;
    *p_xRatio = 0.0f;
    if ( hHwElement == NULL )
        hHwElement = GLI_fn_hHwMorphElement(p_stObject, sIndex, bScene, p_hEnd, p_xRatio);
    return hHwElement;
}

/* an element's vertices whole (one per point and UV pair its faces use) and its triangles,
   made resident by the driver; NULL when it cannot be */
static GLI_tdxHandleToHwElement GLI_fn_hLoadHwElement(GEO_tdstGeometricObject *p_stObject,
                                                       GEO_tdstElementIndexedTriangles *p_stElement)
{
    GLI_tdstHwElementDesc stDesc;
    GLI_tdxHandleToHwElement hHwElement = NULL;
    long lNbPoints = p_stObject->xNbPoints;
    long lNbUV = p_stElement->xNbElementUV;
    long lNbFaces = p_stElement->xNbFaces;
    long lNbCorners, lCorner, lNbVertices = 0;
    unsigned long ulMapSize = 1, ulMapMask;
    unsigned long *d_ulMapKey;
    long *d_lMapVertex;
    MTH_tdxReal *d_xPosition, *d_xNormal, *d_xUV;
    unsigned short *d_uwIndex, *d_uwPoint;

    if ( lNbFaces <= 0 || lNbPoints <= 0 || p_stObject->d_stListOfPoints == NULL
         || p_stElement->d_stListOfFacesTripled == NULL
         || (lNbUV > 0 && (p_stElement->d_stListOfFacesTripledIndexUV == NULL || p_stElement->d_stListOfElementUV == NULL)) )
        return NULL;
    lNbCorners = 3 * lNbFaces;
    while ( ulMapSize < (unsigned long)lNbCorners * 2 )
        ulMapSize *= 2;
    ulMapMask = ulMapSize - 1;
    d_ulMapKey = (unsigned long *)malloc(ulMapSize * sizeof(unsigned long));
    d_lMapVertex = (long *)malloc(ulMapSize * sizeof(long));
    d_xPosition = (MTH_tdxReal *)malloc((size_t)lNbCorners * 3 * sizeof(MTH_tdxReal));
    d_xNormal = (MTH_tdxReal *)malloc((size_t)lNbCorners * 3 * sizeof(MTH_tdxReal));
    d_xUV = (MTH_tdxReal *)malloc((size_t)lNbCorners * 2 * sizeof(MTH_tdxReal));
    d_uwIndex = (unsigned short *)malloc((size_t)lNbCorners * sizeof(unsigned short));
    d_uwPoint = (unsigned short *)malloc((size_t)lNbCorners * sizeof(unsigned short));
    if ( d_ulMapKey == NULL || d_lMapVertex == NULL || d_xPosition == NULL || d_xNormal == NULL
         || d_xUV == NULL || d_uwIndex == NULL || d_uwPoint == NULL )
        goto end;
    /* every byte 0xFF: GLI_C_ulHwMapFree, at the width unsigned long has on the target */
    memset(d_ulMapKey, 0xFF, ulMapSize * sizeof(unsigned long));

    for ( lCorner = 0 ; lCorner < lNbCorners ; lCorner++ )
    {
        long lPoint = p_stElement->d_stListOfFacesTripled[lCorner / 3].a3_xIndex[lCorner % 3];
        long lUV = lNbUV > 0 ? p_stElement->d_stListOfFacesTripledIndexUV[lCorner / 3].a3_xIndex[lCorner % 3] : 0;
        unsigned long ulKey, ulSlot;

        if ( lPoint < 0 || lPoint >= lNbPoints || lUV < 0 || (lNbUV > 0 && lUV >= lNbUV) )
            goto end;
        ulKey = ((unsigned long)lPoint << 16) | (unsigned long)lUV;
        for ( ulSlot = (ulKey * 2654435761u) & ulMapMask ;
              d_ulMapKey[ulSlot] != ulKey && d_ulMapKey[ulSlot] != GLI_C_ulHwMapFree ;
              ulSlot = (ulSlot + 1) & ulMapMask )
            ;
        if ( d_ulMapKey[ulSlot] != ulKey )
        {
            MTH3D_tdstVector *p_stPoint = &p_stObject->d_stListOfPoints[lPoint];

            if ( lNbVertices == GLI_C_lHwMaxVertices )
                goto end;
            d_ulMapKey[ulSlot] = ulKey;
            d_lMapVertex[ulSlot] = lNbVertices;
            d_xPosition[3 * lNbVertices + 0] = p_stPoint->xX;
            d_xPosition[3 * lNbVertices + 1] = p_stPoint->xY;
            d_xPosition[3 * lNbVertices + 2] = p_stPoint->xZ;
            if ( p_stObject->d_stListOfPointsNormals != NULL )
            {
                MTH3D_tdstVector *p_stNormal = &p_stObject->d_stListOfPointsNormals[lPoint];

                d_xNormal[3 * lNbVertices + 0] = p_stNormal->xX;
                d_xNormal[3 * lNbVertices + 1] = p_stNormal->xY;
                d_xNormal[3 * lNbVertices + 2] = p_stNormal->xZ;
            }
            d_xUV[2 * lNbVertices + 0] = lNbUV > 0 ? p_stElement->d_stListOfElementUV[lUV].xU : 0.0f;
            d_xUV[2 * lNbVertices + 1] = lNbUV > 0 ? p_stElement->d_stListOfElementUV[lUV].xV : 0.0f;
            d_uwPoint[lNbVertices] = (unsigned short)lPoint;
            lNbVertices++;
        }
        d_uwIndex[lCorner] = (unsigned short)d_lMapVertex[ulSlot];
    }

    stDesc.lNbVertices = lNbVertices;
    stDesc.d_xPosition = d_xPosition;
    stDesc.d_xNormal = p_stObject->d_stListOfPointsNormals != NULL ? d_xNormal : NULL;
    stDesc.d_xUV = d_xUV;
    stDesc.lNbTriangles = lNbFaces;
    stDesc.d_uwIndex = d_uwIndex;
    stDesc.d_uwPoint = d_uwPoint;
    hHwElement = GLI_DRV_g_xLoadElementIndexedTriangles(&stDesc);

end:
    free(d_ulMapKey);
    free(d_lMapVertex);
    free(d_xPosition);
    free(d_xNormal);
    free(d_xUV);
    free(d_uwIndex);
    free(d_uwPoint);
    return hHwElement;
}

void GLI_fn_vHwLoadGeometricObject(GEO_tdstGeometricObject *p_stObject, SNA_tdxWideAddress xElementList)
{
    long lElement;

    if ( !GLI_gs_lHardwareDriver || p_stObject == NULL || p_stObject->d_xListOfElementsTypes == NULL
         || p_stObject->d_stListOfElements == NULL )
        return;
    for ( lElement = 0 ; lElement < p_stObject->xNbElements ; lElement++ )
    {
        void *p_vElement = p_stObject->d_stListOfElements[lElement];
        GLI_tdxHandleToHwElement hHwElement;
        GLI_tdstHwTwin *p_stSlot;

        if ( p_stObject->d_xListOfElementsTypes[lElement] != GEO_C_xElementIndexedTriangles || p_vElement == NULL
             || GLI_fn_hHwElement(p_vElement) != NULL || !GLI_fn_bTwinRoom() )
            continue;
        hHwElement = GLI_fn_hLoadHwElement(p_stObject, (GEO_tdstElementIndexedTriangles *)p_vElement);
        if ( hHwElement == NULL )
            continue;
        p_stSlot = GLI_fn_p_stTwinSlot(p_vElement);
        if ( p_stSlot->p_vElement == NULL )
            GLI_gs_ulTwinUsed++;
        p_stSlot->p_vElement = p_vElement;
        p_stSlot->p_stObject = p_stObject;
        p_stSlot->xSource = SNA_fn_xWideReadPointer(xElementList + 4 * (SNA_tdxWideAddress)lElement);
        p_stSlot->hHwElement = hHwElement;
        GLI_gs_ulTwinCount++;
    }
}

void GLI_fn_vHwForgetRange(SNA_tdxWideAddress xBase, unsigned long ulSize)
{
    unsigned long ulSlot;
    long lEntry;

    for ( lEntry = 0 ; lEntry < GLI_C_lHwMaxMorphEnds ; lEntry++ )
    {
        GLI_tdstHwMorphEnd *p_stEntry = &GLI_gs_a_stHwMorphEnd[lEntry];

        if ( p_stEntry->p_stStart != NULL && (p_stEntry->xStartSource - xBase < ulSize || p_stEntry->xEndSource - xBase < ulSize) )
        {
            if ( GLI_gs_lHardwareDriver && p_stEntry->hHwElement != NULL )
                GLI_DRV_g_vFreeElement(p_stEntry->hHwElement);
            p_stEntry->p_stStart = NULL;
            p_stEntry->hHwElement = NULL;
        }
    }

    for ( ulSlot = 0 ; ulSlot < GLI_gs_ulTwinSize && GLI_gs_ulTwinCount > 0 ; ulSlot++ )
    {
        GLI_tdstHwTwin *p_stSlot = &GLI_gs_d_stTwin[ulSlot];

        if ( p_stSlot->p_vElement != NULL && p_stSlot->p_vElement != GLI_C_p_vHwTwinRemoved
             && p_stSlot->xSource - xBase < ulSize )
        {
            if ( GLI_gs_lHardwareDriver )
                GLI_DRV_g_vFreeElement(p_stSlot->hHwElement);
            p_stSlot->p_vElement = GLI_C_p_vHwTwinRemoved;
            p_stSlot->hHwElement = NULL;
            GLI_gs_ulTwinCount--;
        }
    }
}

/* FIX(BUGS.md#36) */
/* A driver's elements live in its device: before the device closes they are given back, else
   their handles would name places in the next device's buffers. The twins stay in the table and
   are made again, from their objects, once a device is open. */
void GLI_fn_vHwReleaseTwins(void)
{
    unsigned long ulSlot;
    long lEntry;

    for ( lEntry = 0 ; lEntry < GLI_C_lHwMaxMorphEnds ; lEntry++ )
    {
        if ( GLI_gs_a_stHwMorphEnd[lEntry].hHwElement != NULL )
            GLI_DRV_g_vFreeElement(GLI_gs_a_stHwMorphEnd[lEntry].hHwElement);
        GLI_gs_a_stHwMorphEnd[lEntry].hHwElement = NULL;
        GLI_gs_a_stHwMorphEnd[lEntry].bRefused = 0;
    }

    for ( ulSlot = 0 ; ulSlot < GLI_gs_ulTwinSize ; ulSlot++ )
    {
        GLI_tdstHwTwin *p_stSlot = &GLI_gs_d_stTwin[ulSlot];

        if ( p_stSlot->hHwElement != NULL )
        {
            GLI_DRV_g_vFreeElement(p_stSlot->hHwElement);
            p_stSlot->hHwElement = NULL;
        }
    }
}

void GLI_fn_vHwReloadTwins(void)
{
    unsigned long ulSlot;
    unsigned long ulNbReloaded = 0;
    Uint64 ulStart = SDL_GetTicks();

    if ( !GLI_gs_lHardwareDriver )
        return;
    for ( ulSlot = 0 ; ulSlot < GLI_gs_ulTwinSize ; ulSlot++ )
    {
        GLI_tdstHwTwin *p_stSlot = &GLI_gs_d_stTwin[ulSlot];

        if ( p_stSlot->p_vElement == NULL || p_stSlot->p_vElement == GLI_C_p_vHwTwinRemoved || p_stSlot->hHwElement != NULL )
            continue;
        p_stSlot->hHwElement = GLI_fn_hLoadHwElement(p_stSlot->p_stObject,
                                                     (GEO_tdstElementIndexedTriangles *)p_stSlot->p_vElement);
        if ( p_stSlot->hHwElement == NULL )
        {
            /* the PC branch draws it, as an element the driver refused at load */
            p_stSlot->p_vElement = GLI_C_p_vHwTwinRemoved;
            GLI_gs_ulTwinCount--;
        }
        else
            ulNbReloaded++;
    }
    SDL_Log("GLI: %lu elements' twins made again in %lu ms", ulNbReloaded, (unsigned long)(SDL_GetTicks() - ulStart));
}

/*----------------------------------------------------------------------------------------*/
/* The draw of an element through its twin                                                 */
/*----------------------------------------------------------------------------------------*/
/* The hardware branch while the CPU still lights (docs/PLAN.md "Vulkan renderer", V1d):
   GLI_xSendObjectToViewportWithLights runs as on the PC branch, and each element whose twin
   the driver draws is sent as matrices, camera and the CPU's per-point colours in place of
   its clipped screen triangles. The elements the PC branch draws differently stay there:
   environment mapped UVs (computed per point), the water plane's clipping and culling, the
   sinus effect (points moved on the CPU), the menu's depth. The driver refuses the rest
   (its z-sorted list). R2_GLI_HW=0 in the environment keeps every element on the PC branch. */

#define GLI_C_lHwUVOfElement        0x400000l   /* the element's UVs, not the computed ones */
#define GLI_C_lHwNoWaterCull        0x100000l   /* no point culled by the water plane */
#define GLI_C_lHwBackfaceTest       0x400l
#define GLI_C_lHwBackfaceInverted   0x80000l
#define GLI_C_lHwMirrorFlip         0x2000000l
#define GLI_C_lHwWaterClip          0x200l
#define GLI_C_xHwUVScale            0.5f        /* the texture's cycling modes 4 (U) and 8 (V) */

/* the PC branch's 1/z bias of objects drawn over coplanar ones: -(-1e-4) */
static const unsigned long GLI_gs_ulHwMinusEpsBits = 0xB8D1B717UL;

/* a position as a column-major 4x4: columns I, J, K (the axes' images) and the translation */
void GLI_fn_vHwMatrixOfPosition(GLI_tdstHwMatrix *p_stMatrix, POS_tdstCompletePosition *p_stPosition)
{
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal *a16_xValue = p_stMatrix->a16_xValue;

    POS_fn_vGetTransformMatrix(p_stPosition, &stI, &stJ, &stK);
    POS_fn_vGetTranslationVector(p_stPosition, &stT);
    a16_xValue[0] = stI.xX;  a16_xValue[1] = stI.xY;  a16_xValue[2] = stI.xZ;  a16_xValue[3] = 0.0f;
    a16_xValue[4] = stJ.xX;  a16_xValue[5] = stJ.xY;  a16_xValue[6] = stJ.xZ;  a16_xValue[7] = 0.0f;
    a16_xValue[8] = stK.xX;  a16_xValue[9] = stK.xY;  a16_xValue[10] = stK.xZ; a16_xValue[11] = 0.0f;
    a16_xValue[12] = stT.xX; a16_xValue[13] = stT.xY; a16_xValue[14] = stT.xZ; a16_xValue[15] = 1.0f;
}

/* the PC light pipeline's light list (GLI/pc_light_pipeline.c) */
extern unsigned char g_ucTableOfActiveLightsForChar[300];
extern long gs_CurrentNumberOfLightInViewport;

extern unsigned long __fastcall GLI_bIsObjectIntersectWithSphericalLight(struct GLI_tdstLight_ *p_stLight,
                                                                 GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals);

/* the current object's lighting (GLI_fn_vHwSetObjectLighting) */
static const ISI_tdstColor *GLI_gs_d_stHwStartColors = NULL;
static GLI_tdstHwObjectLight GLI_gs_a_stHwObjectLight[GLI_C_lHwMaxObjectLights];
static long GLI_gs_lHwNbObjectLights = 0;
static long GLI_gs_bHwLightsOnCPU = 0;

/* The object's start colours and the lights the driver computes, with the terms the PC light
   pipeline computes per object (GLI_vSendObjectToLights and the functions it calls), in its
   order; the CPU's colours hold more when the sinus effect rewrote the start colours, the
   water depth colour is on, a spot or box light lights the object or it has more lights than
   the driver takes. The ambient light adds to the element's colour terms. */
void GLI_fn_vHwSetObjectLighting(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
                                 const struct ISI_tdstColor_ *d_stRLI, long bSinusColors)
{
    POS_tdstCompletePosition *p_stMatrix = p_stGlobals->gs_st_CurrentMatrix;
    POS_tdstCompletePosition stInverse;
    POS_tdstCompletePosition stCombined;
    MTH_tdxReal xMaxScale;
    long bInverse = 0;
    long lLight;

    GLI_gs_d_stHwStartColors = d_stRLI;
    GLI_gs_lHwNbObjectLights = 0;
    GLI_gs_bHwLightsOnCPU = bSinusColors
        || ((bWaterPlaneState & 1UL) != 0 && (bWaterPlaneState & GLI_C_lWaterPlaneNoFog) == 0);
    xMaxScale = POS_fn_xGetMaxScale(p_stMatrix);
    for ( lLight = 0 ; lLight < gs_CurrentNumberOfLightInViewport ; lLight++ )
    {
        struct GLI_tdstLight_ *p_stLight = gs_aDEF_p_CurrentListOfLight[lLight];
        GLI_tdstHwObjectLight *p_stHw;
        unsigned char ucIsAlpha;

        /* FIX(BUGS.md#60): one that is off lights nothing, as GLI_vSendObjectToLights has it */
        if ( p_stLight == NULL || p_stLight->b_lOnOff == 0 || p_stLight->bValid == 0 || g_ucTableOfActiveLightsForChar[lLight] == 0 )
            continue;
        /* the parallel light with limit lights no point of an object with a bounding sphere
           (GLI_vSendObjectToParallelLightOtherType: it returns when the object's sphere meets the
           light's, and else every point of the object is at least the light's radius away, where
           its points' test fails) */
        if ( p_stLight->lTypeOfLight == GLI_C_lParallelLight_With_Limit
             && (MTH_M_ulInterpretFloatAsLong(p_stGlobals->stRadiusOfCurrentBoundingSphere) & 0x7FFFFFFFUL) != 0 )
            continue;
        if ( p_stLight->lTypeOfLight == GLI_C_lHotSpotLight || p_stLight->lTypeOfLight == GLI_C_lParallelLight_With_Limit )
        {
            GLI_gs_bHwLightsOnCPU = 1;
            continue;
        }
        /* the ambient light adds to the colour terms; the fog light and other types add nothing
           per point (GLI_vSendObjectToLights has no branch for them) */
        if ( p_stLight->lTypeOfLight != GLI_C_lParallelLight && p_stLight->lTypeOfLight != GLI_C_lSphericalLight )
            continue;
        if ( p_stLight->lTypeOfLight == GLI_C_lSphericalLight
             && GLI_bIsObjectIntersectWithSphericalLight(p_stLight, p_stGlobals) == 0 )
            continue;
        if ( GLI_gs_lHwNbObjectLights == GLI_C_lHwMaxObjectLights )
        {
            GLI_gs_bHwLightsOnCPU = 1;
            continue;
        }
        p_stHw = &GLI_gs_a_stHwObjectLight[GLI_gs_lHwNbObjectLights++];
        memset(p_stHw, 0, sizeof(*p_stHw));
        p_stHw->stColor = p_stLight->stColor;
        p_stHw->xMaxScale = xMaxScale;
        ucIsAlpha = p_stLight->ucIsAlpha;
        if ( p_stLight->lTypeOfLight == GLI_C_lParallelLight )
        {
            /* GLI_vSendObjectToParallelLight: the light's z row through the
               object's rotation */
            MTH3D_tdstMatrix *p_stRotation = &p_stMatrix->stRotationMatrixPriv;
            MTH_tdxReal xL3C = p_stLight->stMatrix.stRotationMatrixPriv.stCol_0.xZ;
            MTH_tdxReal xL48 = p_stLight->stMatrix.stRotationMatrixPriv.stCol_1.xZ;
            MTH_tdxReal xL54 = p_stLight->stMatrix.stRotationMatrixPriv.stCol_2.xZ;

            p_stHw->lKind = GLI_C_lHwLightParallel;
            p_stHw->lChannels = ucIsAlpha == 0 ? 0 : ucIsAlpha == 1 ? 1 : 2;
            p_stHw->stVector.xX = xL54 * p_stRotation->stCol_0.xZ + xL48 * p_stRotation->stCol_0.xY
                                  + xL3C * p_stRotation->stCol_0.xX;
            p_stHw->stVector.xY = xL54 * p_stRotation->stCol_1.xZ + xL48 * p_stRotation->stCol_1.xY
                                  + xL3C * p_stRotation->stCol_1.xX;
            p_stHw->stVector.xZ = xL54 * p_stRotation->stCol_2.xZ + xL48 * p_stRotation->stCol_2.xY
                                  + xL3C * p_stRotation->stCol_2.xX;
            continue;
        }
        p_stHw->xNear2 = p_stLight->xNear * p_stLight->xNear;
        p_stHw->xFar2 = p_stLight->xFar * p_stLight->xFar;
        POS_fn_vMulMatrixMatrix(&stCombined, p_stGlobals->gs_st_CameraMatrix, &p_stLight->stMatrix);
        POS_fn_vGetTranslationVector(&stCombined, &p_stHw->stCameraOrigin);
        if ( p_stLight->bIsPainting != 0 )
        {
            /* GLI_vSendObjectToSphericalPaintingLight */
            p_stHw->lKind = GLI_C_lHwLightPainting;
            p_stHw->lChannels = ucIsAlpha == 0 ? 0 : ucIsAlpha == 1 ? 1 : 2;
            p_stHw->xSpan = p_stHw->xNear2 == p_stHw->xFar2 ? 1.0f : 1.0f / (p_stHw->xFar2 - p_stHw->xNear2);
            continue;
        }
        /* GLI_vSendObjectToSphericalLightMain: the light's position in object space */
        p_stHw->lChannels = ucIsAlpha == 1 ? 1 : ucIsAlpha == 2 ? 2 : 0;
        if ( !bInverse )
        {
            POS_fn_vInvertMatrix(&stInverse, p_stMatrix);
            bInverse = 1;
        }
        MTH3D_M_vMulMatrixVector(&p_stHw->stVector, &stInverse.stTransformMatrixPriv,
                                 &p_stLight->stMatrix.stTranslationVectorPriv);
        MTH3D_M_vAddVector(&p_stHw->stVector, &stInverse.stTranslationVectorPriv, &p_stHw->stVector);
        if ( MTH_M_xAbs(xMaxScale - 1.0f) < 0.05 )
        {
            /* GLI_vSendObjectToSphericalLightNoScale */
            p_stHw->lKind = GLI_C_lHwLightSpherical;
            p_stHw->xSpan = p_stHw->xNear2 != p_stHw->xFar2 ? 1.0f / (p_stHw->xFar2 - p_stHw->xNear2) : 1.0f;
        }
        else
        {
            /* GLI_vSendObjectToSphericalLight */
            p_stHw->lKind = GLI_C_lHwLightSphericalScaled;
            p_stHw->xSpan = p_stHw->xNear2 != p_stHw->xFar2 ? xMaxScale / (p_stHw->xFar2 - p_stHw->xNear2) : xMaxScale;
        }
    }
}

static long GLI_fn_bHwBranchWanted(void)
{
    static long s_lWanted = -1;

    if ( s_lWanted < 0 )
    {
        const char *szValue = getenv("R2_GLI_HW");

        s_lWanted = !(szValue != NULL && szValue[0] == '0');
    }
    return s_lWanted;
}

long GLI_fn_bHwSendElement(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals, short sIndex)
{
    GEO_tdstGeometricObject *p_stObject = p_stGlobals->p_stObj;
    GLI_tdxHandleToHwElement hHwElement;
    GLI_tdxHandleToHwElement hHwEnd = NULL;     /* a morph copy's: its end twin */
    MTH_tdxReal xMorphRatio = 0.0f;
    long bDrawn;
    GLI_tdstCamera *p_stCamera = p_stGlobals->p_stCurrentCamera;
    GLI_tdstTexture *p_stTexture = p_stGlobals->p_stCurrentTexture;
    long lHierachMask = p_stGlobals->lHierachDrawMask;
    long lDrawMask = p_stGlobals->lCurrentDrawMask;
    GLI_tdstHwCamera stCamera;
    GLI_tdstHwObject stObject;
    GLI_tdstHwDraw stDraw;
    MTH_tdxReal *a16_xP;

    if ( !GLI_gs_lHardwareDriver || !GLI_fn_bHwBranchWanted() )
        return 0;
    hHwElement = GLI_fn_hHwElementOfObject(p_stObject, sIndex, 0, &hHwEnd, &xMorphRatio);
    if ( hHwElement == NULL
         || (lDrawMask & GLI_C_lHwUVOfElement) == 0
         || (lDrawMask & GLI_C_lHwNoWaterCull) == 0
         || (p_stGlobals->lClippingModeMask & GLI_C_lHwWaterClip) != 0
         || (g_cSinusEffectState == 1 && (lHierachMask & GLI_C_lHasNotSinusEffect) == 0)
         || (g_cSinusEffectState == 2 && (lHierachMask & GLI_C_lHasNotSinusEffect) != 0)
         || g_cSinusEffectState == 3
         || p_stGlobals->lDisplayMenuIsDetected != 0 )
        return 0;

    /* the camera: view, and the projection to the screen's pixels (x, y over w = z) with the
       PC branch's 1/z = 0.25 / z in z over w */
    memset(&stCamera, 0, sizeof(stCamera));
    GLI_fn_vHwMatrixOfPosition(&stCamera.stView, &p_stCamera->stMatrix);
    a16_xP = stCamera.stProjection.a16_xValue;
    a16_xP[0] = p_stCamera->stScale.xX * p_stCamera->xScreen;
    a16_xP[5] = p_stCamera->stScale.xY * p_stCamera->xScreen;
    a16_xP[8] = p_stCamera->stTrans.xX;
    a16_xP[9] = p_stCamera->stTrans.xY;
    a16_xP[11] = 1.0f;
    a16_xP[14] = 0.25f;
    stCamera.xNear = p_stCamera->xNear;
    stCamera.a4_xClipWindow[0] = (MTH_tdxReal)p_stGlobals->p_stVpt->dwClipLeftInPix;
    stCamera.a4_xClipWindow[1] = (MTH_tdxReal)p_stGlobals->p_stVpt->dwClipRightInPix;
    stCamera.a4_xClipWindow[2] = (MTH_tdxReal)p_stGlobals->p_stVpt->dwClipTopInPix;
    stCamera.a4_xClipWindow[3] = (MTH_tdxReal)p_stGlobals->p_stVpt->dwClipBottomInPix;

    memset(&stObject, 0, sizeof(stObject));
    stObject.ulObjectId = (unsigned long)(size_t)p_stObject;
    stObject.ulFlags = GLI_C_ulHwObjectVisible;
    /* FIX(BUGS.md#52): the matrix the PC branch draws with (gs_st_CurrentMatrixMultiplyedWithCameraMatrix),
       without the camera */
    GLI_fn_vHwMatrixOfPosition(&stObject.stMatrix,
                               GEO_bIsLookAt(p_stObject) ? g_p_stCurrentMatrix : HIE_fn_p_stGetDrawnMatrix());
    stObject.stPreviousMatrix = stObject.stMatrix;

    memset(&stDraw, 0, sizeof(stDraw));
    stDraw.lNbPoints = p_stObject->xNbPoints;
    stDraw.p_vColor = &p_stGlobals->GLI_ScreenPoint[0].ulPackedColor;
    stDraw.lColorStride = sizeof(GLI_tdstAligned2DVector);
    if ( p_stGlobals->xFogIsOn )
    {
        stDraw.p_vFog = p_stGlobals->GLI_aDEF_stColorsRLIS;
        stDraw.lFogStride = 4;
    }
    stDraw.a2_xScaleUV[0] = stDraw.a2_xScaleUV[1] = 1.0f;
    if ( p_stTexture != NULL )
    {
        if ( p_stTexture->lIncrementIsEnable )
        {
            stDraw.a2_xAddUV[0] = p_stTexture->xAddU;
            stDraw.a2_xAddUV[1] = p_stTexture->xAddV;
        }
        if ( p_stTexture->ucCyclingMode & 4 )
            stDraw.a2_xScaleUV[0] = GLI_C_xHwUVScale;
        if ( p_stTexture->ucCyclingMode & 8 )
        {
            /* FIX(BUGS.md#59): 1 is added before the scale, as the PC branch does (GLI_PL_ScaleV) */
            stDraw.a2_xAddUV[1] += 1.0f;
            stDraw.a2_xScaleUV[1] = GLI_C_xHwUVScale;
        }
    }
    if ( lDrawMask & GLI_C_lHwBackfaceTest )
    {
        long bPositive = (lHierachMask & GLI_C_lHwMirrorFlip) ? (lDrawMask & GLI_C_lHwBackfaceInverted) != 0
                                                              : (lDrawMask & GLI_C_lHwBackfaceInverted) == 0;

        stDraw.lCull = bPositive ? GLI_C_lHwCullNegative : GLI_C_lHwCullPositive;
    }
    if ( (lHierachMask & GLI_C_lNotForceZSorting) == 0 )
        stDraw.xDepthOffset = -*(const float *)&GLI_gs_ulHwMinusEpsBits;
    stDraw.d_wStartColor = (const short *)GLI_gs_d_stHwStartColors;
    stDraw.stColorsMul = p_stGlobals->GLI_stColorsMul;
    stDraw.stColorsAdd = p_stGlobals->GLI_stColorsAdd;
    stDraw.bAlphaPerPoint = (lDrawMask & GLI_C_lIsNotLightAlphaSensitive) == 0;
    if ( GLI_gs_bHwLightsOnCPU )
        stDraw.ulFlags |= GLI_C_ulHwDrawLightsOnCPU;
#ifdef RAYMAN2_MODERN
    if ( SCT_g_lSceneView != SCT_C_lSceneViewNone )
        SCT_fn_vSceneElementSent(p_stGlobals, sIndex, &stDraw);
#endif /* RAYMAN2_MODERN */

    GLI_DRV_g_vSetCamera(&stCamera);
    GLI_DRV_g_vSetObjectMatrix(&stObject);
    GLI_DRV_g_vSetObjectLights(GLI_gs_lHwNbObjectLights, GLI_gs_a_stHwObjectLight);
    if ( hHwEnd != NULL )
        bDrawn = GLI_DRV_g_xSendElementMorphTriangles(hHwElement, hHwEnd, xMorphRatio, GLI_C_lHwMaterialOfStates, &stDraw);
    else
        bDrawn = GLI_DRV_g_xSendElementIndexedTriangles(hHwElement, GLI_C_lHwMaterialOfStates, &stDraw);
    if ( !bDrawn )
        return 0;
    /* as the PC branch's send */
    p_stGlobals->lCurrentDrawMask |= 2;
    return 1;
}
#endif /* RAYMAN2_WIDE_LEVELS */
