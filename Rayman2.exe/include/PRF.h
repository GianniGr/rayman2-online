/*=========================================================================
 * PRF.h : profiler (original engine structure: PRF module)
 *
 * Chronos per function slot, started and stopped around the parts of a frame, with a user data
 * that says which part of the slot runs. Compiled in only under USE_PROFILER (CMake R2_PROFILER,
 * off by default and in every regression gate); without it every call is an empty macro, as in
 * the original engine structure.
 *
 * The fork keeps the original interface (PRF_fn_vStartChrono / PRF_fn_vStopChrono per slot,
 * PRF_fn_vComputeAllChrono once per frame) and sends the chronos to an external profiler
 * (src/PRF/Profile.c) instead of the on-screen raster: every chrono is a zone, every frame a frame
 * mark. Slots after PRF_C_ulGLI8 are the fork's own (no slot of the original covers them).
 *=========================================================================*/

#ifndef _PRF_H__
#define _PRF_H__

#include "acp_base.h"

/* ======================================== Constants ========================================*/

#define PRF_C_lMaxNbFunction        50

/* Functions */
#define PRF_C_ulFctMainLoop         0
#define PRF_C_ulFctDisplay          1
#define PRF_C_ulFctAI               2
#define PRF_C_ulFctCollisions       3
#define PRF_C_ulFctCollisionsChar   4
#define PRF_C_ulFctDNM              5
#define PRF_C_ulFctAnimPlayer       6
#define PRF_C_ulFctInput            7
#define PRF_C_ulFctEditor           8
#define PRF_C_ulFctSoundInit        9
#define PRF_C_ulFctSound            9
#define PRF_C_ulFctFlip             10
#define PRF_C_ulFctMainMisc         11
#define PRF_C_ulFctIADNMPLAMisc     12
#define PRF_C_ulFctHIE              13
#define PRF_C_ulWaitFor3dFx         14
#define PRF_C_ulFctDisplaySpecific  15
#define PRF_C_ulFctDisplayCommon    16
#define PRF_C_ulFctDisplaySprite    17
#define PRF_C_ulFctMicroInput       18
#define PRF_C_ulGLI2                19
#define PRF_C_ulGLI3                20
#define PRF_C_ulGLI4                21
#define PRF_C_ulGLI5                22
#define PRF_C_ulGLI6                23
#define PRF_C_ulGLI7                24
#define PRF_C_ulGLI8                25

/* the fork's slots */
#define PRF_C_ulFctLogic            26  /* world update of fn_vEngine */
#define PRF_C_ulFctSendSector       27  /* sector draw (SCT) */
#define PRF_C_ulFctSendToViewport   28  /* GLI_xSendListToViewport */
#define PRF_C_ulFctDisplayFix       29  /* fn_vDisplayFix */
#define PRF_C_ulFctEndScene         30  /* GLI_PC_fn_vEndScene */
#define PRF_C_ulFctCamera           31  /* CAM_fn_vCameraManagement */
#define PRF_C_ulFctParticles        32  /* particles, AGO */
#define PRF_C_ulFctGeoDraw          33  /* GEO object draw (GLI_xDraw3DObject...) */
#define PRF_C_ulFctDrvDraw          34  /* driver: triangles to the device */
#define PRF_C_ulFctDrvTexture       35  /* driver: texture loads */
#define PRF_C_ulFctSoundMix         36  /* sound mixer */
#define PRF_C_ulFctLight            37  /* lights */
#define PRF_C_ulFctFrameWait        38  /* frame pacing wait */
#define PRF_C_ulFctLoad             39  /* level load */
#define PRF_C_ulFctDrvClip          40  /* driver: clipping and staging */
#define PRF_C_ulFctDrvState         41  /* driver: state changes */
#define PRF_C_ulFctStaticWorld      42  /* static geometry of the visible sectors (HIE) */
#define PRF_C_ulFctCharacters       43  /* characters of the visible sectors (HIE) */
#define PRF_C_ulFctShadow           44  /* shadows (SHW) */
#define PRF_C_ulFctAGO              45  /* particles and AGO draw (AGO_vProcessAllParts) */
#define PRF_C_ulFctBlendAnim        46  /* animations between two frames (PlaBlend) */
#define PRF_C_ulFctLastFork         47

/* a counter shown beside the chronos: animations not played this frame */
#define PRF_C_ulIdpNbSkippedAnims   0

/* Data for functions */
#define M_DATA_FOR_FUNCTIONS(a,b)   ((void*)((a+1)*256+(b)))

#define PRF_C_pvMisc                ((void*)0)
#define PRF_C_pvGetDevice           ((void*)1)
#define PRF_C_pvSendToViewPort      ((void*)2)
#define PRF_C_pvSendFix             ((void*)3)
#define PRF_C_pvSendSector          ((void*)4)
#define PRF_C_pvSendActor           ((void*)5)
#define PRF_C_pvSendToList          ((void*)6)
#define PRF_C_pvRest                ((void*)9)
#define PRF_C_pvLight               ((void*)10)
#define PRF_C_pvStack               ((void*)11)
#define PRF_C_pvShadow              ((void*)12)

/* ===========================================================================================*/

#if defined(USE_PROFILER)

/* init module */
void PRF_fn_vInitProfileModule(void);
/* DesInit module */
void PRF_fn_vDesInitProfileModule(void);
/* start and stop a chrono (the original's are inline __fastcall; here calls into the backend) */
void PRF_fn_vStartChrono(unsigned long _ulFunctionNumber, void *p_vUserData);
void PRF_fn_vStopChrono(unsigned long _ulFunctionNumber, void *p_vUserData);
/* Must be called each trame: closes the frame */
void PRF_fn_vComputeAllChrono(void);
/* a counter shown beside the chronos (the original's independant variables) */
void PRF_fn_vSetIndependantVariableName(unsigned long i, char *_szName);
void PRF_fn_vSetIndependantVariable(unsigned long i, long lValue);

/* not carried by the external profiler */
#define PRF_fn_lGetIndependantVariable(Var)     0
#define PRF_fn_lIncIndependantVariable(Var,Inc)
#define PRF_fn_vIncreaseVariable(Var,Data,Inc)
#define PRF_fn_vReinitAllChrono()
#define PRF_fn_vUpdateMonitorFrequency(_ulFrequency)

#else /* USE_PROFILER */

#define PRF_fn_vInitProfileModule()
#define PRF_fn_vDesInitProfileModule()
#define PRF_fn_vStartChrono(Chrono,Data)
#define PRF_fn_vStopChrono(Chrono,Data)
#define PRF_fn_vComputeAllChrono()
#define PRF_fn_vSetIndependantVariableName(Var,Name)
#define PRF_fn_vSetIndependantVariable(Var,Inc)
#define PRF_fn_lGetIndependantVariable(Var)     0
#define PRF_fn_lIncIndependantVariable(Var,Inc)
#define PRF_fn_vIncreaseVariable(Var,Data,Inc)
#define PRF_fn_vReinitAllChrono()
#define PRF_fn_vUpdateMonitorFrequency(_ulFrequency)

#endif /* USE_PROFILER */

#endif /* _PRF_H__ */
