#pragma once

#define GLI_C_lMaxTimeForLensFlare    8
#define GLI_C_MaxLensFlare            10

/* 0x005036C0 */
typedef struct stLensFlareTab_ tdstLensFlareTab ;
struct stLensFlareTab_ {
  void *p_vReference[GLI_C_MaxLensFlare] ;
  long lApparitionTrame[GLI_C_MaxLensFlare] ;
  long lCounter[GLI_C_MaxLensFlare] ;
  char bIntersect[GLI_C_MaxLensFlare] ;
  long lNumberOfLensFlare ;
} ;

extern tdstLensFlareTab g_stLensFlare;   /* 0x005036C0 */

void __cdecl GLI_vSetLensFlareRef ( void *p_vRef ) ;      /* 0x00428DD0 */
char __cdecl GLI_cRegisterLensFlare (void *p_vRef) ;      /* 0x00428DE0 */
void __cdecl GLI_vUnregisterLensFlare(void *p_vRef) ;     /* 0x00428E60 */
long __cdecl GLI_lLensFlareExist(void *p_vRef) ;          /* 0x00428ED0 */
void __cdecl GLI_vInitLensFlare (void) ;                  /* 0x00428F00 */

/* 0x004291E0 */
struct GLD_tdstViewportAttributes_;
struct GEO_tdstGeometricObject_;
struct GEO_tdstIndexedSprite_;
struct GLI_tdstInternalGlobalValuesFor3dEngine_;
void
GLI_vDrawIndexedSprite ( struct GLD_tdstViewportAttributes_ *p_stVpt ,
                         struct GEO_tdstGeometricObject_ *p_stObj ,
                         struct GEO_tdstIndexedSprite_ *p_stISpr ,
						 struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
