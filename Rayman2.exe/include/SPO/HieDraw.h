#ifndef RAYMAN2_SPO_HIEDRAW_H
#define RAYMAN2_SPO_HIEDRAW_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "SPO/HieHand.h"

/* 0x0045C210 */
extern void HIE_fn_vSendStaticWorldToViewport(
	GLD_tdxHandleToViewportAttributes _hVpt,
	HIE_tdxHandleToSuperObject   _hSprObj,
	long _DrawMask,
	long _lCullingResult
);

extern void HIE_fn_vSendCharacterToViewport(
	GLD_tdxHandleToViewportAttributes _hVpt,
	HIE_tdxHandleToSuperObject   _hSprObj,
	long _DrawMask,
	long _lCullingResult
);

/* 0x0045C850 */
extern void HIE_fn_hFindAllMirrorsInHierarchy(
	GLD_tdxHandleToViewportAttributes _hVpt ,
	HIE_tdxHandleToSuperObject   _hSprObj,
	HIE_tdxHandleToSuperObject *p_hHandleOfMirror,
	ACP_tdxHandleOfObject	*p_hHandleOfGeometricMirror,
	short *p_shNbOfMirrors,
	short shNbMaxOfMirrors
);

/* 0x0045CC80 */
struct GLD_tdstViewportAttributes_;
extern ACP_tdxBool HIE_fn_bSendSPOToFixViewport ( struct GLD_tdstViewportAttributes_ *p_stFixViewportAttr, long _lDrawMask ) ;

/* 0x0045CD30 */
extern GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject( HIE_tdxHandleToSuperObject  h_SuperObject );

POS_tdstCompletePosition *HIE_hRetrieveCurrentMatrix(void);

/* 0x004315F0 */
ACP_tdxHandleToRadiosity ISI_hComputeBlendRLI(ACP_tdxHandleToRadiosity hRLI1, ACP_tdxHandleToRadiosity hRLI2, ACP_tdxIndex xNumISILOD, float xPercent);

/* The display between two logic steps (HIE/HieBlend.c) */
/* Jumps, drawn whole (measured over the 75 parts of the regression run: steady motion of actors
   and camera stays under 4 per step, teleports and camera cuts go from 4 to above 64). A move
   above 4 is a jump; a turn of the camera above about 45 degrees in one step is a cut (trace
   below 1 + 2 cos 45); an actor's turn above 120 degrees is taken whole by the blend itself. */
#define HIE_C_xBlendMaxSqrMove      MTH_M_xFloatToReal(16.0f)
#define HIE_C_xBlendCameraMinTrace  MTH_M_xFloatToReal(2.4f)
#define HIE_C_xBlendActorMinTrace   MTH_C_ZERO
struct GLD_tdstViewportAttributes_;   /* a parameter list alone would give the tag its own scope */
void HIE_fn_vSnapshotLocalMatrices(struct HIE_tdstSuperObject_ *_hDynamicWorld, struct GLD_tdstViewportAttributes_ *_hVpt);
ACP_tdxBool HIE_fn_bBeginBlend(struct GLD_tdstViewportAttributes_ *_hVpt, MTH_tdxReal *_p_xFactor);
void HIE_fn_vEndBlend(void);
void HIE_fn_vInitBlendedCameraMatrixStack(POS_tdstCompletePosition *_p_stBottom);
ACP_tdxBool HIE_fn_bPushOnBlendedCameraMatrixStack(struct HIE_tdstSuperObject_ *_hSprObj);
POS_tdstCompletePosition *HIE_fn_p_stGetStepCameraMatrix(void);
void HIE_fn_vRestartBlend(void);
/* Frame interpolation on (TRUE, the default) or off: draws between two steps show the step
   (Port Options; the snapshot and the blend are skipped, GAM/GameEng.c) */
void HIE_fn_vSetBlendOn(ACP_tdxBool _bOn);
ACP_tdxBool HIE_fn_bIsBlendOn(void);
POS_tdstCompletePosition *HIE_fn_p_stGetStepViewCameraMatrix(void);
POS_tdstCompletePosition *HIE_fn_p_stGetBlendedCharacterMatrix(struct HIE_tdstSuperObject_ *_hSprObj, POS_tdstCompletePosition *_p_stBuffer);
POS_tdstCompletePosition *HIE_fn_p_stGetDrawnLocalMatrix(struct HIE_tdstSuperObject_ *_hSprObj, POS_tdstCompletePosition *_p_stBuffer);
ACP_tdxBool HIE_fn_bSetDrawnLocalMatrix(struct HIE_tdstSuperObject_ *_hSprObj, POS_tdstCompletePosition *_p_stMatrix);

#endif
