#pragma once
/*
 =======================================================================================
  Name        : GLI_hwdrv.h
  Description : The hardware transform-and-lighting branch of GLI: the
                entry points of the bound driver when it offers them (GLI/hwdrv_st.h).
                The engine's side: GLI_fnl_InitDll binds them, the draws ask
                GLI_fn_lIsHardwareDriver before taking the branch.
 =======================================================================================
 */

#include "GLI/hwdrv_st.h"

extern GLI_tdxHandleToHwElement (__cdecl *GLI_DRV_g_xLoadElementIndexedTriangles)(const GLI_tdstHwElementDesc *p_stElement);
extern void (__cdecl *GLI_DRV_g_vFreeElement)(GLI_tdxHandleToHwElement hElement);
extern void (__cdecl *GLI_DRV_g_vSetMaterial)(long lIndex, const GLI_tdstHwMaterial *p_stMaterial);
extern void (__cdecl *GLI_DRV_g_vFreeMaterials)(void);
extern void (__cdecl *GLI_DRV_g_vSetCamera)(const GLI_tdstHwCamera *p_stCamera);
extern void (__cdecl *GLI_DRV_g_vSetLights)(long lNbLights, const GLI_tdstHwLight *d_stLight);
extern void (__cdecl *GLI_DRV_g_vSetObjectMatrix)(const GLI_tdstHwObject *p_stObject);
extern void (__cdecl *GLI_DRV_g_vSetObjectLights)(long lNbLights, const GLI_tdstHwObjectLight *d_stLight);
extern long (__cdecl *GLI_DRV_g_xSendElementIndexedTriangles)(GLI_tdxHandleToHwElement hElement, long lMaterial,
                                                            const GLI_tdstHwDraw *p_stDraw);

/**********************************************************************************************/
/* Name: GLI_fn_vBindHardwareDriver */
/* Goal: Bind the hardware entry points of the driver's table (GLI/Specif/GLI_Drivers.h); none */
/*       when the table has none */
/**********************************************************************************************/
struct GLI_tdstDriver_;
void GLI_fn_vBindHardwareDriver(const struct GLI_tdstDriver_ *p_stDriver);

/**********************************************************************************************/
/* Name: GLI_fn_lIsHardwareDriver */
/* Goal: 1 when the bound driver offers the hardware branch, else 0 */
/**********************************************************************************************/
long GLI_fn_lIsHardwareDriver(void);

#ifdef RAYMAN2_WIDE_LEVELS
#include "GEO.h"
#include "MMG/SNA_wide.h"

/**********************************************************************************************/
/* Name: GLI_fn_vHwLoadGeometricObject */
/* Goal: The GPU twins of a geometric object's indexed-triangle elements, made in the bound */
/*       driver when it offers the hardware branch (the console's platform element made at */
/*       load). xElementList: the object's element list in the image (the elements' sources) */
/**********************************************************************************************/
void GLI_fn_vHwLoadGeometricObject(GEO_tdstGeometricObject *p_stObject, SNA_tdxWideAddress xElementList);

/**********************************************************************************************/
/* Name: GLI_fn_vHwForgetRange */
/* Goal: Free the GPU twins of the elements built from an image block's range (the block is */
/*       freed: the level's at the next level, the fix's at its reload) */
/**********************************************************************************************/
void GLI_fn_vHwForgetRange(SNA_tdxWideAddress xBase, unsigned long ulSize);

/**********************************************************************************************/
/* Name: GLI_fn_vHwReleaseTwins, GLI_fn_vHwReloadTwins */
/* Goal: Give the GPU twins back to the driver before its device closes, and make them again */
/*       in the device opened after it (a display mode change) */
/**********************************************************************************************/
void GLI_fn_vHwReleaseTwins(void);
void GLI_fn_vHwReloadTwins(void);

struct GLI_tdstInternalGlobalValuesFor3dEngine_;
struct ISI_tdstColor_;
/**********************************************************************************************/
/* Name: GLI_fn_bHwSendElement */
/* Goal: Draw an indexed-triangle element of the object being drawn through its GPU twin, */
/*       with the CPU's colours (in place of the PC branch's send of its screen triangles); */
/*       0 when the PC branch draws it */
/**********************************************************************************************/
long GLI_fn_bHwSendElement(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals, short sIndex);
/* the object's lighting before the PC light pipeline computes it: its start colours (its RLI
   list, NULL: none), whether the sinus effect rewrote them, and its lights' terms */
void GLI_fn_vHwSetObjectLighting(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
                                 const struct ISI_tdstColor_ *d_stRLI, long bSinusColors);

/**********************************************************************************************/
/* Name: GLI_fn_hHwElement */
/* Goal: The GPU twin of an element, NULL when it has none (the PC branch draws it) */
/**********************************************************************************************/
GLI_tdxHandleToHwElement GLI_fn_hHwElement(void *p_vElement);

/**********************************************************************************************/
/* Name: GLI_fn_hHwElementOfObject */
/* Goal: The GPU twin an object's element is drawn from. A morphed object's: its start twin, */
/*       with the end twin and the ratio (else NULL and 0). bScene: for the scene feed, which */
/*       also takes waiting morphs and ends with other corners; the original's draw does not */
/**********************************************************************************************/
GLI_tdxHandleToHwElement GLI_fn_hHwElementOfObject(GEO_tdstGeometricObject *p_stObject, short sIndex, long bScene,
                                                   GLI_tdxHandleToHwElement *p_hEnd, MTH_tdxReal *p_xRatio);

/**********************************************************************************************/
/* Name: GLI_fn_vHwMatrixOfPosition */
/* Goal: A position as the drivers' 4x4 matrix */
/**********************************************************************************************/
void GLI_fn_vHwMatrixOfPosition(GLI_tdstHwMatrix *p_stMatrix, struct POS_stCompletePosition *p_stPosition);

/**********************************************************************************************/
/* Name: GLI_fn_vHwClearMorphs, GLI_fn_vHwSetMorph */
/* Goal: The frame's morphed objects (MOR, GEO_fn_vMorphAddInMainLoop): the copy p_stMorph */
/*       is p_stStart's points moved towards p_stEnd's by xRatio; the hardware branch draws */
/*       its elements from the two sources' GPU twins (GLI_DRV_xSendElementMorphTriangles) */
/**********************************************************************************************/
void GLI_fn_vHwClearMorphs(void);
void GLI_fn_vHwSetMorph(GEO_tdstGeometricObject *p_stMorph, GEO_tdstGeometricObject *p_stStart,
                        GEO_tdstGeometricObject *p_stEnd, MTH_tdxReal xRatio, long bWaiting);
#endif /* RAYMAN2_WIDE_LEVELS */

