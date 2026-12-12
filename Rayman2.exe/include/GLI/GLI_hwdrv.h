#pragma once
/*
 =======================================================================================
  Name        : GLI_hwdrv.h
  Description : The hardware transform-and-lighting branch of GLI (USE_GLI_HW): the
                entry points of the bound driver when it offers them (GLI/hwdrv_st.h).
                The engine's side: GLI_fnl_InitDll binds them, the draws ask
                GLI_fn_lIsHardwareDriver before taking the branch.
 =======================================================================================
 */
#ifdef USE_GLI_HW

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
/* Goal: Bind the hardware entry points of the driver GLI_fnl_InitDll loaded: all of them when */
/*       it answers "Hardware" with GLI_C_lHardwareVersion and exports each, else none */
/**********************************************************************************************/
#ifdef GLI_tdhDriver
/* (where GLI/GLI_pc.h names the driver type: the binding code) */
void GLI_fn_vBindHardwareDriver(GLI_tdhDriver hDriver);
#endif /* GLI_tdhDriver */

/**********************************************************************************************/
/* Name: GLI_fn_lIsHardwareDriver */
/* Goal: 1 when the bound driver offers the hardware branch, else 0 */
/**********************************************************************************************/
long GLI_fn_lIsHardwareDriver(void);

/**********************************************************************************************/
/* Name: GLI_fn_vHwSetShadowCaster */
/* Goal: The objects sent next cast the drawn actors' shadow (1) or not (0): the character */
/*       draw sets it around an actor's send (SHW_fn_vSetShadowCaster) */
/**********************************************************************************************/
void GLI_fn_vHwSetShadowCaster(long bCaster);

struct GLI_tdstHwMatrix_;
/**********************************************************************************************/
/* Name: GLI_fn_vHwSetShadowView */
/* Goal: The frame's view of the drawn actors' shadow map, world to its clip space (NULL: no */
/*       map), handed to the driver with the camera (SHW_fn_vInitShadowView) */
/**********************************************************************************************/
void GLI_fn_vHwSetShadowView(const struct GLI_tdstHwMatrix_ *p_stShadow);

/**********************************************************************************************/
/* Name: GLI_fn_vHwSetPointShadows */
/* Goal: The moving lights that cast shadows by a map of their own (lNbLights, at most */
/*       GLI_C_lHwNbPointShadows: world position and far radius, four reals each; their near */
/*       radius), handed to the driver with the camera (SCT/Specif/SectMov.c) */
/**********************************************************************************************/
void GLI_fn_vHwSetPointShadows(long lNbLights, const MTH_tdxReal *a_xLights, const MTH_tdxReal *a_xNear);

#ifdef RAYMAN2_WIDE_LEVELS
#include "GEO/GEO_types.h"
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
/* Name: GLI_fn_vHwClearMorphs, GLI_fn_vHwSetMorph */
/* Goal: The frame's morphed objects (MOR, GEO_fn_vMorphAddInMainLoop): the copy p_stMorph */
/*       is p_stStart's points moved towards p_stEnd's by xRatio; the hardware branch draws */
/*       its elements from the two sources' GPU twins (GLI_DRV_xSendElementMorphTriangles) */
/**********************************************************************************************/
void GLI_fn_vHwClearMorphs(void);
void GLI_fn_vHwSetMorph(GEO_tdstGeometricObject *p_stMorph, GEO_tdstGeometricObject *p_stStart,
                        GEO_tdstGeometricObject *p_stEnd, MTH_tdxReal xRatio);
#endif /* RAYMAN2_WIDE_LEVELS */

#endif /* USE_GLI_HW */
