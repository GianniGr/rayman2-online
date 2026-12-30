#pragma once

#include "GLI/Specif/PC_Globals.h"
#include "MTH/MTH3D.h"
#include "GLD/GLD_Pub.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "GLI/GLI_Defn.h"
#include "GEO.h"

/* 0x0042A8C0 */
struct GLI_tdstLight_;
struct GLD_tdstViewportAttributes_;
struct GEO_tdstGeometricObject_;
void __cdecl
GLI_xSendObjectToViewport ( struct GLD_tdstViewportAttributes_ *p_stVpt ,
                            struct GEO_tdstGeometricObject_ *p_stObj ,
                            struct GLI_tdstLight_ *p_stLight ,
                            long lDrawModeMask);

extern void
GLI_vCreateObjectsReference();

struct GLI_tdstCamera_;
extern ACP_tdxBool GLI_vAdjustCameraToMirror(
							ACP_tdxHandleOfObject hHandleOfGometricMirror,
						   GEO_tdxHandleToMatrix	hGlobalMatrixOfMirror,
						   GEO_tdxHandleToMatrix	hGlobalMatrixOfCamera,
						   struct GLI_tdstCamera_ *pstCamera,
						   GLD_tdstViewportAttributes *p_stVpt,
						   long lDrawModeMask);
/* 0x00403290 */
void GLI_fn_vInitMenuBackground(void);
/* 0x00424440 */
void __cdecl GLI_fn_vDisplayMenuBackground(void *pvParam);
/* 0x004A724C */
extern struct GEO_tdstGeometricObject_ *GLI_g_hMenuBackgroundObject;
extern void                            *GLI_gp_stMenuBackgroundElement;

/* 0x0042A980 */
void
    GLI_xSetRLIForNextObjectToDraw ( ISI_tdstColor *p_ListOfRLI,GEO_tdstGeometricObject *p_stObj);

/* 0x0042A300 */
void GLI_vSetGlobalAlpha(MTH_tdxReal Alpha);
MTH_tdxReal GLI_vGetGlobalAlpha(void);

/* 0x0042AAE0 */
void __cdecl GLI_xSendObjectToViewportWithLights(
    GLD_tdstViewportAttributes        *p_stVpt,
    GEO_tdstGeometricObject           *p_stObj,
    long                               lDrawModeMask);

/* 0x0042A410 */
struct GLI_tdstInternalGlobalValuesFor3dEngine_;
void __cdecl GLI_vDoMaterialSelection(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);

/* 0x004294F0 */
void
    GLI_vDraw2DSprite ( GLD_tdstViewportAttributes *p_stVpt ,
                       MTH_tdxReal  xXPointA,
                       MTH_tdxReal  xXPointB,
                       MTH_tdxReal  xYPointA,
                       MTH_tdxReal  xYPointB,
                       ACP_tdxHandleOfMaterial hMaterial);

extern void GLI_xComputeLightForObject(GEO_tdstGeometricObject *p_stObj,
                                GEO_tdstColor *Tab_stColor);

/* 0x004A72AC */
extern char g_GLI_bForceAAAColor;

/* 0x0042A990 */
void __cdecl GLI_xSendObjectElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);
