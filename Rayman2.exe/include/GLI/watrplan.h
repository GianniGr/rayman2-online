#ifndef MATERPLANEH
#define MATERPLANEH

#include "MTH/MTH3D.h"
struct GLI_tdstInternalGlobalValuesFor3dEngine_;   /* file scope: the prototypes below name it */

#define GLI_C_l2DPlaneIsEnable 1
#define GLI_C_lWaterPlaneHorizonIsNotInScreen 2
#define GLI_C_lWaterPlaneDoItForAll 4
#define GLI_C_lWaterPlaneCameraIsInWater 8
#define GLI_C_lWaterPlaneNoRefraction 16
#define GLI_C_lWaterPlaneNoSinusMoves 32
#define GLI_C_lWaterPlaneNoFog 64

extern void GLI_vInitWaterplaneModule();   /* 0x00423AB0 */
extern void GLI_vSetWaterplaneOn();        /* 0x004239C0 */
extern void GLI_vSetWaterplaneOff();       /* 0x004239D0 */
struct GLD_tdstViewportAttributes_;
extern void GLI_vSetWaterplane(struct GLD_tdstViewportAttributes_ *p_stVpt,MTH3D_tdstVector *p_stNormale,MTH_tdxReal xDistance);   /* 0x00423990 */
extern void GLI_vWaterplaneDisable2DSinus();   /* 0x004239E0 */
/* 0x004239F0 */
extern void GLI_vFogWaterPlaneEffect(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobalsParrameters,long xStart,long xNumber);
/* 0x00423D00 */
extern void __cdecl GLI_DoSinusEffetOnRLI(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
                                          long lFirstVertex, long lNbVertices);

#define C_SinusEffect_cAffectSecondViewPort	1
#define C_SinusEffect_cUseZFactor			2

extern char g_cSinusEffectState;   /* 0x0050409C */
extern char g_cSinusEffectFlag;    /* 0x00504088 */
extern char GLI_fn_SinusEffect_cIsSecondViewportAffected( void );                        /* 0x00423C40 */
extern void GLI_fn_SinusEffect_vSetFlag( char _cFlag );                                  /* 0x00423C20 */
extern char GLI_fn_SinusEffect_vGetFlag( void );                                         /* 0x00423C30 */
extern void GLI_fn_SinusEffect_vSetState( char _cState );                                /* 0x00423C00 */
extern char GLI_fn_SinusEffect_vGetState( void );                                        /* 0x00423C10 */
extern void GLI_fn_SinusEffect_vSetFreq( long _lXFreq, long _lYFreq, long _lZFreq );     /* 0x00423C50 */
extern void GLI_fn_SinusEffect_vSetAmplitude( MTH3D_tdstVector *_p_stAmpVector );        /* 0x00423C70 */

extern void GLI_vSetSinusEffectOnRLIAmp ( MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue ) ;   /* 0x00423E60 */
extern void GLI_vSetSinusEffectOnRLIBase ( MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue ) ;  /* 0x00423E80 */
extern void GLI_vSetSinEffetBase (MTH_tdxReal xBase) ;                                                   /* 0x00423EA0 */
extern void GLI_vSaveSinusContext ( void ) ;                                                             /* 0x00423EB0 */
extern void GLI_vRestoreSinusContext ( void ) ;                                                          /* 0x00423F60 */

void GLI_vUpdateEffectData( unsigned long _ulDeltaT );   /* 0x00423C90 */

/* 0x00423DA0 */
void __cdecl GLI_vSinusEffetOn3DVertex(float *p_xPoint);

extern long bWaterPlaneState;               /* 0x504080 */

#endif
